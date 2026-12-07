// Stand-alone check of the FastSTL core, outside 3ds Max.
//   stl_bench.exe <file.stl> [--verify]
// Prints one line of key=value results. --verify also rebuilds the weld a second, independent
// way (sort every corner) and checks that every kept triangle points at the same coordinates.
#include "stl_core.h"
#include <psapi.h>
#include <algorithm>
#include <cstdio>
#pragma comment(lib, "psapi.lib")

static double peakMB() {
    PROCESS_MEMORY_COUNTERS pmc{}; pmc.cb = sizeof(pmc);
    GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc));
    return pmc.PeakWorkingSetSize / 1048576.0;
}

static inline uint32_t norm0(uint32_t v) { return v == 0x80000000u ? 0u : v; }

struct Corner { uint32_t x, y, z; };

static bool verify(const wchar_t* path, const faststl::Result& r, double& sec, std::string& why) {
    auto t0 = std::chrono::steady_clock::now();
    faststl::MappedFile mf; std::string err;
    if (!mf.open(path, err)) { why = err; return false; }
    if (r.ascii) { why = "verify supports binary STL only"; return false; }
    const uint8_t* p = mf.data();
    uint64_t n = r.inTris;
    // 1) independent unique count: sort all corners
    std::vector<Corner> all((size_t)n * 3);
    for (uint64_t i = 0; i < n; ++i) {
        uint32_t c[9]; std::memcpy(c, p + 84 + i * 50 + 12, 36);
        for (int k = 0; k < 3; ++k) all[i * 3 + k] = { norm0(c[k*3]), norm0(c[k*3+1]), norm0(c[k*3+2]) };
    }
    auto less = [](const Corner& a, const Corner& b) {
        if (a.x != b.x) return a.x < b.x; if (a.y != b.y) return a.y < b.y; return a.z < b.z; };
    std::sort(all.begin(), all.end(), less);
    uint64_t uniq = all.empty() ? 0 : 1;
    for (size_t i = 1; i < all.size(); ++i)
        if (all[i].x != all[i-1].x || all[i].y != all[i-1].y || all[i].z != all[i-1].z) ++uniq;
    std::vector<Corner>().swap(all);
    if (uniq != r.keys.size() / 3) {
        char b[160]; sprintf_s(b, "unique mismatch: sort %llu vs hash %zu", uniq, r.keys.size() / 3);
        why = b; return false;
    }
    // 2) every kept triangle points at the input coordinates, in order
    size_t j = 0;
    for (uint64_t i = 0; i < n; ++i) {
        uint32_t c[9]; std::memcpy(c, p + 84 + i * 50 + 12, 36);
        for (auto& v : c) v = norm0(v);
        auto same = [&](int a, int b) { return c[a*3]==c[b*3] && c[a*3+1]==c[b*3+1] && c[a*3+2]==c[b*3+2]; };
        if (same(0,1) || same(1,2) || same(0,2)) continue;   // dropped as degenerate
        if (j + 3 > r.tris.size()) { why = "fewer triangles than expected"; return false; }
        for (int k = 0; k < 3; ++k) {
            const uint32_t* key = &r.keys[(size_t)r.tris[j + k] * 3];
            if (key[0] != c[k*3] || key[1] != c[k*3+1] || key[2] != c[k*3+2]) {
                char b[120]; sprintf_s(b, "triangle %llu corner %d points at wrong vertex", i, k);
                why = b; return false;
            }
        }
        j += 3;
    }
    if (j != r.tris.size()) { why = "more triangles than expected"; return false; }
    sec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    return true;
}

// Winding check after the weld: an edge shared by two triangles should be walked in opposite
// directions. Same-direction pairs mean neighbours face opposite ways (flipped patches).
static void orient(const faststl::Result& r) {
    size_t nt = r.tris.size() / 3;
    std::vector<uint64_t> e; e.reserve(nt * 3);
    for (size_t t = 0; t < nt; ++t) {
        uint64_t a = r.tris[t*3], b = r.tris[t*3+1], c = r.tris[t*3+2];
        e.push_back(a << 32 | b); e.push_back(b << 32 | c); e.push_back(c << 32 | a);
    }
    std::sort(e.begin(), e.end());
    uint64_t sameDir = 0, opposite = 0, open = 0;
    for (size_t i = 0; i < e.size(); ++i) {
        if (i > 0 && e[i] == e[i-1]) { ++sameDir; continue; }
        uint64_t rev = (e[i] & 0xFFFFFFFFull) << 32 | (e[i] >> 32);
        if (std::binary_search(e.begin(), e.end(), rev)) ++opposite; else ++open;
    }
    // opposite counts each consistent shared edge twice (once from each side)
    printf("orient: consistent_shared_edges=%llu flipped_pairs=%llu open_edges=%llu flipped_share=%.4f\n",
           opposite / 2, sameDir, open, (double)sameDir / (double)(sameDir + opposite / 2 + 1));
}

int wmain(int argc, wchar_t** argv) {
    if (argc < 2) { fwprintf(stderr, L"usage: stl_bench <file.stl> [--verify|--orient]\n"); return 2; }
    bool doVerify = argc > 2 && wcscmp(argv[2], L"--verify") == 0;
    bool doOrient = argc > 2 && wcscmp(argv[2], L"--orient") == 0;
    faststl::Result r;
    int lastPct = -1;
    bool ok = faststl::load(argv[1], r, [&](int pct) { lastPct = pct; return true; });
    printf("ok=%d format=%s in_tris=%llu verts_before=%llu verts_after=%zu degenerate=%llu kept_tris=%zu "
           "sec_open=%.3f sec_read_weld=%.3f peak_mb=%.0f progress_calls_last=%d%s%s\n",
           ok ? 1 : 0, r.ascii ? "ascii" : "binary", r.inTris, r.inCorners, r.keys.size() / 3,
           r.degenerate, r.tris.size() / 3, r.secMap, r.secWeld, peakMB(), lastPct,
           r.error.empty() ? "" : " error=", r.error.c_str());
    if (!ok) return 1;
    if (doOrient) { orient(r); return 0; }
    if (doVerify) {
        double sec = 0; std::string why;
        bool v = verify(argv[1], r, sec, why);
        printf("verify=%s sec_verify=%.3f %s\n", v ? "PASS" : "FAIL", sec, why.c_str());
        return v ? 0 : 3;
    }
    return 0;
}
