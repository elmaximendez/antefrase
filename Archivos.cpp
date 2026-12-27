#define DR_WAV_IMPLEMENTATION
#define DR_MP3_IMPLEMENTATION
#define DR_FLAC_IMPLEMENTATION
#define DR_WAV_NO_STDIO
#define DR_MP3_NO_STDIO
#define DR_FLAC_NO_STDIO
#include "dr_wav.h"
#include "dr_mp3.h"
#include "dr_flac.h"
#include "Archivos.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#ifdef _WIN32
# ifndef NOMINMAX
#  define NOMINMAX
# endif
# include <windows.h>
# include <ole2.h>
# include <shlobj.h>
# include <shellapi.h>
#else
# include <sys/stat.h>
#endif

namespace af {

#ifdef _WIN32
static std::wstring ancho(const std::string& s) { const int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0); std::wstring w(size_t(std::max(1, n)), 0); MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, &w[0], n); w.resize(wcslen(w.c_str())); return w; }
static std::string angosto(const wchar_t* w) { const int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr); std::string s(size_t(std::max(1, n)), 0); WideCharToMultiByte(CP_UTF8, 0, w, -1, &s[0], n, nullptr, nullptr); s.resize(std::strlen(s.c_str())); return s; }
static FILE* abrirF(const std::string& r, const char* modo) { return _wfopen(ancho(r).c_str(), ancho(modo).c_str()); }
#else
static FILE* abrirF(const std::string& r, const char* modo) { return std::fopen(r.c_str(), modo); }
#endif

static void aMono(const float* p, uint64_t n, unsigned c, std::vector<float>& m) { m.assign(size_t(n), 0.f); for (uint64_t i = 0; i < n; ++i) { float s = 0; for (unsigned k = 0; k < c; ++k) s += p[i * c + k]; m[size_t(i)] = s / float(c); } }
bool leerMp3(const unsigned char* d, size_t n, std::vector<float>& m, double& sr) {
    drmp3_config c{}; drmp3_uint64 q = 0; float* p = drmp3_open_memory_and_read_pcm_frames_f32(d, n, &c, &q, nullptr); if (!p) return false;
    aMono(p, q, c.channels, m); sr = c.sampleRate; drmp3_free(p, nullptr); return q > 64;
}
bool leerAudio(const std::string& r, std::vector<float>& m, double& sr) {
    FILE* f = abrirF(r, "rb"); if (!f) return false;
    std::vector<unsigned char> d; unsigned char b[65536]; size_t k; while ((k = std::fread(b, 1, sizeof b, f)) > 0 && d.size() < (size_t(1) << 30)) d.insert(d.end(), b, b + k);
    std::fclose(f); if (d.size() < 64) return false;
    unsigned c = 0, s = 0; drwav_uint64 n = 0;
    if (float* p = drwav_open_memory_and_read_pcm_frames_f32(d.data(), d.size(), &c, &s, &n, nullptr)) { aMono(p, n, c, m); sr = s; drwav_free(p, nullptr); return n > 64; }
    drflac_uint64 q = 0; if (float* p = drflac_open_memory_and_read_pcm_frames_f32(d.data(), d.size(), &c, &s, &q, nullptr)) { aMono(p, q, c, m); sr = s; drflac_free(p, nullptr); return q > 64; }
    return leerMp3(d.data(), d.size(), m, sr);
}

std::string carpetaExportar() {
#ifdef _WIN32
    wchar_t w[MAX_PATH] = {}; if (FAILED(SHGetFolderPathW(nullptr, CSIDL_PERSONAL | CSIDL_FLAG_CREATE, nullptr, 0, w))) return {};
    const std::string c = angosto(w) + "\\Antefrase"; CreateDirectoryW(ancho(c).c_str(), nullptr); return c + "\\";
#else
    const char* h = std::getenv("HOME"); const std::string c = std::string(h ? h : "/tmp") + "/Antefrase"; mkdir(c.c_str(), 0755); return c + "/";
#endif
}
bool existe(const std::string& r) { FILE* f = abrirF(r, "rb"); if (f) std::fclose(f); return f != nullptr; }

bool escribirWav(const std::string& r, const float* l, const float* d, size_t n, double sr, double g) {
    FILE* f = abrirF(r, "wb"); if (!f) return false;
    std::vector<uint8_t> b(44 + n * 6); auto p4 = [&](size_t o, uint32_t v) { for (int i = 0; i < 4; ++i) b[o + size_t(i)] = uint8_t(v >> (8 * i)); }; auto p2 = [&](size_t o, unsigned v) { b[o] = uint8_t(v); b[o + 1] = uint8_t(v >> 8); };
    const uint32_t s = uint32_t(std::lround(sr)), t = uint32_t(n * 6);
    std::memcpy(&b[0], "RIFF", 4); p4(4, 36 + t); std::memcpy(&b[8], "WAVEfmt ", 8); p4(16, 16); p2(20, 1); p2(22, 2); p4(24, s); p4(28, s * 6); p2(32, 6); p2(34, 24); std::memcpy(&b[36], "data", 4); p4(40, t);
    size_t o = 44; for (size_t i = 0; i < n; ++i) for (const float v : {l[i], d[i]}) { const int32_t k = int32_t(std::lround(std::max(-1., std::min(1., double(v) * g)) * 8388607)); b[o++] = uint8_t(k); b[o++] = uint8_t(k >> 8); b[o++] = uint8_t(k >> 16); }
    const bool ok = std::fwrite(b.data(), 1, b.size(), f) == b.size(); return std::fclose(f) == 0 && ok;
}

#ifdef _WIN32
// Lo mínimo de OLE para ofrecer un archivo como si se arrastrara desde el Explorador
struct Fuente final : IDropSource {
    LONG c = 1;
    STDMETHODIMP QueryInterface(REFIID i, void** p) override { if (IsEqualIID(i, IID_IUnknown) || IsEqualIID(i, IID_IDropSource)) { *p = this; AddRef(); return S_OK; } *p = nullptr; return E_NOINTERFACE; }
    STDMETHODIMP_(ULONG) AddRef() override { return ULONG(InterlockedIncrement(&c)); }
    STDMETHODIMP_(ULONG) Release() override { const LONG n = InterlockedDecrement(&c); if (!n) delete this; return ULONG(n); }
    STDMETHODIMP QueryContinueDrag(BOOL esc, DWORD k) override { return esc ? DRAGDROP_S_CANCEL : (k & MK_LBUTTON) ? S_OK : DRAGDROP_S_DROP; }
    STDMETHODIMP GiveFeedback(DWORD) override { return DRAGDROP_S_USEDEFAULTCURSORS; }
};
struct Datos final : IDataObject {
    LONG c = 1; std::wstring ruta; explicit Datos(std::wstring r) : ruta(std::move(r)) {}
    static FORMATETC fmt() { FORMATETC f = {CF_HDROP, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL}; return f; }
    STDMETHODIMP QueryInterface(REFIID i, void** p) override { if (IsEqualIID(i, IID_IUnknown) || IsEqualIID(i, IID_IDataObject)) { *p = this; AddRef(); return S_OK; } *p = nullptr; return E_NOINTERFACE; }
    STDMETHODIMP_(ULONG) AddRef() override { return ULONG(InterlockedIncrement(&c)); }
    STDMETHODIMP_(ULONG) Release() override { const LONG n = InterlockedDecrement(&c); if (!n) delete this; return ULONG(n); }
    STDMETHODIMP QueryGetData(FORMATETC* f) override { return f && f->cfFormat == CF_HDROP && (f->tymed & TYMED_HGLOBAL) ? S_OK : DV_E_FORMATETC; }
    STDMETHODIMP GetData(FORMATETC* f, STGMEDIUM* s) override {
        if (QueryGetData(f) != S_OK) return DV_E_FORMATETC;
        const size_t n = (ruta.size() + 2) * sizeof(wchar_t); HGLOBAL h = GlobalAlloc(GHND, sizeof(DROPFILES) + n); if (!h) return E_OUTOFMEMORY;
        auto* d = static_cast<DROPFILES*>(GlobalLock(h)); d->pFiles = sizeof(DROPFILES); d->fWide = TRUE; std::memcpy(reinterpret_cast<char*>(d) + sizeof(DROPFILES), ruta.c_str(), ruta.size() * sizeof(wchar_t)); GlobalUnlock(h);
        s->tymed = TYMED_HGLOBAL; s->hGlobal = h; s->pUnkForRelease = nullptr; return S_OK;
    }
    STDMETHODIMP GetDataHere(FORMATETC*, STGMEDIUM*) override { return E_NOTIMPL; }
    STDMETHODIMP GetCanonicalFormatEtc(FORMATETC*, FORMATETC* o) override { if (o) o->ptd = nullptr; return E_NOTIMPL; }
    STDMETHODIMP SetData(FORMATETC*, STGMEDIUM*, BOOL) override { return E_NOTIMPL; }
    STDMETHODIMP EnumFormatEtc(DWORD dir, IEnumFORMATETC** e) override { if (dir != DATADIR_GET) return E_NOTIMPL; FORMATETC f = fmt(); return SHCreateStdEnumFmtEtc(1, &f, e); }
    STDMETHODIMP DAdvise(FORMATETC*, DWORD, IAdviseSink*, DWORD*) override { return OLE_E_ADVISENOTSUPPORTED; }
    STDMETHODIMP DUnadvise(DWORD) override { return OLE_E_ADVISENOTSUPPORTED; }
    STDMETHODIMP EnumDAdvise(IEnumSTATDATA**) override { return OLE_E_ADVISENOTSUPPORTED; }
};
bool arrastrarArchivo(const std::string& r) {
    const HRESULT i = OleInitialize(nullptr); ReleaseCapture();
    auto* d = new Datos(ancho(r)); auto* f = new Fuente; DWORD e = 0; const HRESULT h = DoDragDrop(d, f, DROPEFFECT_COPY, &e);
    d->Release(); f->Release(); if (SUCCEEDED(i)) OleUninitialize(); return h == DRAGDROP_S_DROP && e != DROPEFFECT_NONE;
}
void mostrarEnCarpeta(const std::string& r) { ShellExecuteW(nullptr, L"open", L"explorer.exe", (L"/select,\"" + ancho(r) + L"\"").c_str(), nullptr, SW_SHOWNORMAL); }
void areaDePantalla(int& w, int& h) { RECT r = {0, 0, 1920, 1040}; SystemParametersInfoW(SPI_GETWORKAREA, 0, &r, 0); w = r.right - r.left; h = r.bottom - r.top; }
#else
bool arrastrarArchivo(const std::string&) { return false; }
void mostrarEnCarpeta(const std::string&) {}
void areaDePantalla(int& w, int& h) { w = 1920; h = 1040; }
#endif

} // namespace af
