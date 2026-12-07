// FastSTL core: read a binary or ASCII STL and weld identical vertices with a hash table.
// No 3ds Max dependency, so the same code runs in the plugin and in the stand-alone bench.
// Weld rule: two corners merge when their x, y, z are bit-for-bit equal (-0 counts as 0).
// Scanner STLs write each shared corner with the same floats, so this gives the true topology
// in one pass: time grows in step with the triangle count, never with its square.
#pragma once
#define NOMINMAX
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <vector>
#include <string>
#include <functional>
#include <charconv>
#include <chrono>

namespace faststl {

struct Result {
    std::vector<uint32_t> keys;   // unique vertices, 3 float bit patterns each
    std::vector<uint32_t> tris;   // 3 vertex indices per kept triangle
    uint64_t inTris = 0;
    uint64_t inCorners = 0;       // 3 per triangle = vertex count without weld
    uint64_t degenerate = 0;      // triangles dropped because two corners welded together
    bool ascii = false;
    double secMap = 0, secWeld = 0;
    std::string error;            // empty = ok; "cancelled" when the callback asked to stop
};

// pct 0..100. Return false to cancel.
using Progress = std::function<bool(int pct)>;

class Welder {
public:
    explicit Welder(uint64_t expectedCorners) {
        uint64_t want = expectedCorners / 2 + 1024;
        cap_ = 1024;
        while (cap_ < want) cap_ <<= 1;
        slots_.assign(cap_, kEmpty);
    }
    std::vector<uint32_t> keys;

    uint32_t insert(uint32_t x, uint32_t y, uint32_t z) {
        if (x == 0x80000000u) x = 0;
        if (y == 0x80000000u) y = 0;
        if (z == 0x80000000u) z = 0;
        uint64_t mask = cap_ - 1;
        uint64_t h = hash(x, y, z) & mask;
        for (;;) {
            uint32_t s = slots_[h];
            if (s == kEmpty) break;
            const uint32_t* k = &keys[(size_t)s * 3];
            if (k[0] == x && k[1] == y && k[2] == z) return s;
            h = (h + 1) & mask;
        }
        uint32_t id = (uint32_t)(keys.size() / 3);
        keys.push_back(x); keys.push_back(y); keys.push_back(z);
        slots_[h] = id;
        if ((uint64_t)id + 1 > (cap_ * 6) / 10) grow();
        return id;
    }
    void release() { std::vector<uint32_t>().swap(slots_); }

private:
    static constexpr uint32_t kEmpty = 0xFFFFFFFFu;
    uint64_t cap_ = 0;
    std::vector<uint32_t> slots_;

    static uint64_t hash(uint32_t a, uint32_t b, uint32_t c) {
        uint64_t h = (uint64_t)a * 0x9E3779B97F4A7C15ull;
        h ^= (uint64_t)b * 0xC2B2AE3D27D4EB4Full;
        h ^= (uint64_t)c * 0x165667B19E3779F9ull;
        h ^= h >> 29; h *= 0xBF58476D1CE4E5B9ull; h ^= h >> 32;
        return h;
    }
    void grow() {
        cap_ <<= 1;
        slots_.assign(cap_, kEmpty);
        uint64_t mask = cap_ - 1;
        uint32_t n = (uint32_t)(keys.size() / 3);
        for (uint32_t i = 0; i < n; ++i) {
            const uint32_t* k = &keys[(size_t)i * 3];
            uint64_t h = hash(k[0], k[1], k[2]) & mask;
            while (slots_[h] != kEmpty) h = (h + 1) & mask;
            slots_[h] = i;
        }
    }
};

class MappedFile {
public:
    ~MappedFile() { close(); }
    bool open(const wchar_t* path, std::string& err) {
        file_ = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                            FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
        if (file_ == INVALID_HANDLE_VALUE) { err = "cannot open file"; return false; }
        LARGE_INTEGER sz; GetFileSizeEx(file_, &sz); size_ = (uint64_t)sz.QuadPart;
        if (size_ == 0) { err = "empty file"; return false; }
        map_ = CreateFileMappingW(file_, nullptr, PAGE_READONLY, 0, 0, nullptr);
        if (!map_) { err = "cannot map file"; return false; }
        data_ = (const uint8_t*)MapViewOfFile(map_, FILE_MAP_READ, 0, 0, 0);
        if (!data_) { err = "cannot map view"; return false; }
        return true;
    }
    void close() {
        if (data_) UnmapViewOfFile(data_);
        if (map_) CloseHandle(map_);
        if (file_ != INVALID_HANDLE_VALUE) CloseHandle(file_);
        data_ = nullptr; map_ = nullptr; file_ = INVALID_HANDLE_VALUE;
    }
    const uint8_t* data() const { return data_; }
    uint64_t size() const { return size_; }
private:
    HANDLE file_ = INVALID_HANDLE_VALUE, map_ = nullptr;
    const uint8_t* data_ = nullptr;
    uint64_t size_ = 0;
};

inline void addTri(Welder& w, Result& r, const uint32_t c[9]) {
    uint32_t a = w.insert(c[0], c[1], c[2]);
    uint32_t b = w.insert(c[3], c[4], c[5]);
    uint32_t d = w.insert(c[6], c[7], c[8]);
    if (a == b || b == d || a == d) { ++r.degenerate; return; }
    r.tris.push_back(a); r.tris.push_back(b); r.tris.push_back(d);
}

inline bool looksAscii(const uint8_t* p, uint64_t n) {
    if (n < 6 || std::memcmp(p, "solid", 5) != 0) return false;
    uint64_t lim = n < 4096 ? n : 4096;
    for (uint64_t i = 0; i + 5 <= lim; ++i)
        if (std::memcmp(p + i, "facet", 5) == 0) return true;
    return false;
}

inline bool loadBinary(const uint8_t* p, uint64_t size, Result& r, const Progress& cb) {
    uint32_t n; std::memcpy(&n, p + 80, 4);
    uint64_t fit = (size - 84) / 50;
    if (n > fit) n = (uint32_t)fit;          // truncated file: keep the whole triangles
    r.inTris = n; r.inCorners = (uint64_t)n * 3;
    Welder w(r.inCorners);
    r.tris.reserve((size_t)n * 3);
    const uint32_t step = 1u << 18;
    uint32_t c[9];
    for (uint32_t i = 0; i < n; ++i) {
        std::memcpy(c, p + 84 + (uint64_t)i * 50 + 12, 36);
        addTri(w, r, c);
        if ((i & (step - 1)) == 0 && cb && !cb((int)((uint64_t)i * 100 / n))) {
            r.error = "cancelled"; return false;
        }
    }
    w.release();
    r.keys.swap(w.keys);
    return true;
}

inline bool loadAscii(const uint8_t* p, uint64_t size, Result& r, const Progress& cb) {
    r.ascii = true;
    // rough corner estimate: one "vertex" line is at least ~30 bytes
    Welder w(size / 30 + 3);
    const char* s = (const char*)p;
    const char* end = s + size;
    uint32_t c[9]; int k = 0;
    uint64_t nextReport = 0, stepBytes = 16ull << 20;
    while (s < end) {
        // find the next "vertex"
        const char* v = nullptr;
        for (const char* q = s; q + 6 <= end; ++q) {
            if (*q == 'v' && std::memcmp(q, "vertex", 6) == 0) { v = q; break; }
        }
        if (!v) break;
        s = v + 6;
        for (int a = 0; a < 3; ++a) {
            while (s < end && (*s == ' ' || *s == '\t')) ++s;
            float f = 0;
            auto res = std::from_chars(s, end, f);
            if (res.ec != std::errc()) { r.error = "bad number in ASCII STL"; return false; }
            s = res.ptr;
            std::memcpy(&c[k * 3 + a], &f, 4);
        }
        if (++k == 3) { k = 0; ++r.inTris; addTri(w, r, c); }
        uint64_t off = (uint64_t)(s - (const char*)p);
        if (off >= nextReport) {
            nextReport = off + stepBytes;
            if (cb && !cb((int)(off * 100 / size))) { r.error = "cancelled"; return false; }
        }
    }
    r.inCorners = r.inTris * 3;
    w.release();
    r.keys.swap(w.keys);
    return true;
}

inline bool load(const wchar_t* path, Result& r, const Progress& cb) {
    using clk = std::chrono::steady_clock;
    auto t0 = clk::now();
    MappedFile mf;
    if (!mf.open(path, r.error)) return false;
    const uint8_t* p = mf.data(); uint64_t n = mf.size();
    auto t1 = clk::now();
    bool ok;
    if (looksAscii(p, n)) ok = loadAscii(p, n, r, cb);
    else if (n >= 84) ok = loadBinary(p, n, r, cb);
    else { r.error = "file too small for STL"; ok = false; }
    auto t2 = clk::now();
    r.secMap = std::chrono::duration<double>(t1 - t0).count();
    r.secWeld = std::chrono::duration<double>(t2 - t1).count();
    return ok;
}

} // namespace faststl
