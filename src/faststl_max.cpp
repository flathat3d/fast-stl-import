// FastSTL: 3ds Max 2023 STL import with a hash weld, a progress bar and Cancel.
// Sits next to Max's own STL importer (pick "FastSTL" in the file-type list); Max's files are untouched.
// Weld: corners merge when x, y, z are bit-for-bit equal (scanner STLs repeat shared corners exactly).
// Result: one Editable Mesh, all edges visible, smoothing group 1, world coordinates as in the file.
#include "max.h"
#include "impexp.h"
#include "triobj.h"
#include "stl_core.h"
#include <cstdio>

static HINSTANCE hInstance;

BOOL WINAPI DllMain(HINSTANCE h, ULONG reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) { hInstance = h; DisableThreadLibraryCalls(h); }
    return TRUE;
}

class FastSTLImport : public SceneImport {
public:
    int ExtCount() override { return 1; }
    const MCHAR* Ext(int) override { return _M("STL"); }
    const MCHAR* LongDesc() override { return _M("FastSTL import (hash weld, progress, cancel)"); }
    const MCHAR* ShortDesc() override { return _M("FastSTL"); }
    const MCHAR* AuthorName() override { return _M("FLATHAT3D"); }
    const MCHAR* CopyrightMessage() override { return _M(""); }
    const MCHAR* OtherMessage1() override { return _M(""); }
    const MCHAR* OtherMessage2() override { return _M(""); }
    unsigned int Version() override { return 100; }
    void ShowAbout(HWND) override {}
    int DoImport(const MCHAR* name, ImpInterface* ii, Interface* gi, BOOL suppressPrompts) override;
};

class FastSTLClassDesc : public ClassDesc {
public:
    int IsPublic() override { return 1; }
    void* Create(BOOL) override { return new FastSTLImport; }
    const MCHAR* ClassName() override { return _M("FastSTL"); }
    const MCHAR* NonLocalizedClassName() override { return _M("FastSTL"); }
    SClass_ID SuperClassID() override { return SCENE_IMPORT_CLASS_ID; }
    Class_ID ClassID() override { return Class_ID(0x5f3a91c2, 0x2b7e04d8); }
    const MCHAR* Category() override { return _M("Scene Import"); }
};
static FastSTLClassDesc gDesc;

extern "C" {
__declspec(dllexport) const MCHAR* LibDescription() { return _M("FastSTL import"); }
__declspec(dllexport) int LibNumberClasses() { return 1; }
__declspec(dllexport) ClassDesc* LibClassDesc(int i) { return i == 0 ? &gDesc : nullptr; }
__declspec(dllexport) ULONG LibVersion() { return VERSION_3DSMAX; }
__declspec(dllexport) ULONG CanAutoDefer() { return 1; }
}

// Optional timing log for tests: set FASTSTL_LOG=<csv path> before starting Max.
// Columns: file, triangles, verts_before, verts_after, degenerate, sec_read_weld, sec_build, sec_total
static void appendLog(const MCHAR* file, const faststl::Result& r, int vertsAfter, double secBuild, double secTotal) {
    wchar_t logPath[MAX_PATH];
    if (!GetEnvironmentVariableW(L"FASTSTL_LOG", logPath, MAX_PATH)) return;
    char path8[1024] = {};
    WideCharToMultiByte(CP_UTF8, 0, file, -1, path8, sizeof(path8) - 1, nullptr, nullptr);
    FILE* f = _wfopen(logPath, L"ab");
    if (!f) return;
    fprintf(f, "%s,%llu,%llu,%d,%llu,%.3f,%.3f,%.3f\n", path8, r.inTris, r.inCorners, vertsAfter,
            r.degenerate, r.secMap + r.secWeld, secBuild, secTotal);
    fclose(f);
}

int FastSTLImport::DoImport(const MCHAR* name, ImpInterface* ii, Interface* gi, BOOL suppressPrompts) {
    auto t0 = std::chrono::steady_clock::now();
    gi->ProgressStart(_M("FastSTL：讀檔＋合點"), TRUE, nullptr, nullptr);
    faststl::Result r;
    bool ok = faststl::load(name, r, [&](int pct) {
        gi->ProgressUpdate(pct * 85 / 100, TRUE);
        if (gi->GetCancel()) { gi->SetCancel(FALSE); return false; }
        return true;
    });
    if (!ok) {
        gi->ProgressEnd();
        if (r.error == "cancelled") return IMPEXP_CANCEL;
        if (!suppressPrompts) {
            wchar_t msg[256];
            swprintf_s(msg, L"FastSTL 讀不進這個檔：%hs", r.error.c_str());
            MessageBoxW(gi->GetMAXHWnd(), msg, L"FastSTL", MB_OK | MB_ICONWARNING);
        }
        return IMPEXP_FAIL;
    }

    gi->ProgressUpdate(88, TRUE, _M("FastSTL：建立網格"));
    auto tb = std::chrono::steady_clock::now();
    TriObject* obj = CreateNewTriObject();
    if (!obj) { gi->ProgressEnd(); return IMPEXP_FAIL; }
    Mesh& m = obj->GetMesh();
    const int nv = (int)(r.keys.size() / 3);
    const int nf = (int)(r.tris.size() / 3);
    m.setNumVerts(nv);
    m.setNumFaces(nf);
    const float* kf = reinterpret_cast<const float*>(r.keys.data());
    for (int i = 0; i < nv; ++i) m.verts[i] = Point3(kf[i * 3], kf[i * 3 + 1], kf[i * 3 + 2]);
    std::vector<uint32_t>().swap(r.keys);
    for (int f = 0; f < nf; ++f) {
        Face& fc = m.faces[f];
        fc.setVerts((DWORD)r.tris[f * 3], (DWORD)r.tris[f * 3 + 1], (DWORD)r.tris[f * 3 + 2]);
        fc.setEdgeVisFlags(1, 1, 1);
        fc.setSmGroup(1);
    }
    std::vector<uint32_t>().swap(r.tris);
    m.InvalidateGeomCache();
    m.InvalidateTopologyCache();

    ImpNode* node = ii->CreateNode();
    if (!node) { delete obj; gi->ProgressEnd(); return IMPEXP_FAIL; }
    Matrix3 tm; tm.IdentityMatrix();
    node->Reference(obj);
    node->SetTransform(0, tm);
    ii->AddNodeToScene(node);
    const MCHAR* base = wcsrchr(name, L'\\'); base = base ? base + 1 : name;
    std::wstring nodeName(base);
    size_t dot = nodeName.rfind(L'.'); if (dot != std::wstring::npos) nodeName.resize(dot);
    node->SetName(nodeName.c_str());
    gi->ProgressUpdate(97, TRUE);
    double secBuild = std::chrono::duration<double>(std::chrono::steady_clock::now() - tb).count();
    gi->ProgressEnd();
    ii->RedrawViews();
    double secTotal = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();

    wchar_t msg[256];
    swprintf_s(msg, L"FastSTL：%d 面，點 %llu → %d，退化面 %llu，%.1f 秒",
               nf, r.inCorners, nv, r.degenerate, secTotal);
    gi->ReplacePrompt(msg);
    appendLog(name, r, nv, secBuild, secTotal);
    return IMPEXP_SUCCESS;
}
