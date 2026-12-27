#include "Licencia.hpp"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <vector>
#ifdef _WIN32
# ifndef NOMINMAX
#  define NOMINMAX
# endif
# include <windows.h>
# include <shellapi.h>
# include <shlobj.h>
# include <winhttp.h>
#else
# include <sys/stat.h>
#endif

namespace af {

std::string sha256(const std::string& s) {
    static const uint32_t K[64] = {
        0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
        0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
        0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
        0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
    uint32_t h[8] = {0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};
    std::string m = s; m += char(0x80); while (m.size() % 64 != 56) m += char(0);
    const uint64_t bits = uint64_t(s.size()) * 8; for (int i = 7; i >= 0; --i) m += char(bits >> (8 * i));
    auto r = [](uint32_t x, int n) { return x >> n | x << (32 - n); };
    for (size_t o = 0; o < m.size(); o += 64) {
        uint32_t w[64]; for (size_t i = 0; i < 16; ++i) { w[i] = 0; for (size_t k = 0; k < 4; ++k) w[i] = w[i] << 8 | uint8_t(m[o + i * 4 + k]); }
        for (int i = 16; i < 64; ++i) w[i] = w[i-16] + (r(w[i-15],7) ^ r(w[i-15],18) ^ w[i-15] >> 3) + w[i-7] + (r(w[i-2],17) ^ r(w[i-2],19) ^ w[i-2] >> 10);
        uint32_t v[8]; std::copy(h, h + 8, v);
        for (int i = 0; i < 64; ++i) {
            const uint32_t a = v[7] + (r(v[4],6) ^ r(v[4],11) ^ r(v[4],25)) + ((v[4] & v[5]) ^ (~v[4] & v[6])) + K[i] + w[i];
            const uint32_t b = (r(v[0],2) ^ r(v[0],13) ^ r(v[0],22)) + ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]));
            for (int k = 7; k > 0; --k) v[k] = v[k-1];
            v[4] += a; v[0] = a + b;
        }
        for (int i = 0; i < 8; ++i) h[i] += v[i];
    }
    std::string x; char b[9]; for (uint32_t k : h) { std::snprintf(b, sizeof b, "%08x", unsigned(k)); x += b; } return x;
}

// Lo justo de JSON: los valores simples con su camino ("success", "purchase.refunded"). Lo que haya adentro de un texto no cuenta.
static std::map<std::string, std::string> valores(const std::string& j) {
    std::map<std::string, std::string> r; std::vector<std::string> cam; std::string clave; size_t i = 0;
    auto camino = [&] { std::string s; for (size_t k = 1; k < cam.size(); ++k) s += cam[k] + "."; return s + clave; };
    while (i < j.size()) {
        const char c = j[i];
        if (c == '"') {
            std::string t; for (++i; i < j.size() && j[i] != '"'; ++i) { if (j[i] == '\\') ++i; if (i < j.size()) t += j[i]; } ++i;
            size_t k = i; while (k < j.size() && std::isspace(uint8_t(j[k]))) ++k;
            if (k < j.size() && j[k] == ':') { clave = t; i = k + 1; } else if (!clave.empty()) { r[camino()] = t; clave.clear(); }
        }
        else if (c == '{' || c == '[') { cam.push_back(clave); clave.clear(); ++i; }
        else if (c == '}' || c == ']') { if (cam.empty()) return {}; cam.pop_back(); clave.clear(); ++i; }
        else if (std::isalnum(uint8_t(c)) || c == '-') { std::string t; while (i < j.size() && (std::isalnum(uint8_t(j[i])) || std::strchr("+-.", j[i]))) t += j[i++]; if (!clave.empty()) { r[camino()] = t; clave.clear(); } }
        else ++i;
    }
    if (!cam.empty()) return {}; // llegó cortado
    return r;
}

#ifdef _WIN32
static std::wstring ancho(const std::string& s) { const int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0); std::wstring w(size_t(std::max(1, n)), 0); MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, &w[0], n); w.resize(wcslen(w.c_str())); return w; }
static std::string angosto(const wchar_t* w) { const int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr); std::string s(size_t(std::max(1, n)), 0); WideCharToMultiByte(CP_UTF8, 0, w, -1, &s[0], n, nullptr, nullptr); s.resize(std::strlen(s.c_str())); return s; }
static FILE* abrirF(const std::string& r, const char* modo) { return _wfopen(ancho(r).c_str(), ancho(modo).c_str()); }
static bool mover(const std::string& a, const std::string& b) { return MoveFileExW(ancho(a).c_str(), ancho(b).c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0; }
static void crearCarpeta(const std::string& c) { CreateDirectoryW(ancho(c).c_str(), nullptr); }
static std::string carpetaDatos() { wchar_t w[MAX_PATH] = {}; if (FAILED(SHGetFolderPathW(nullptr, CSIDL_APPDATA | CSIDL_FLAG_CREATE, nullptr, 0, w))) return {}; return angosto(w) + "\\Antefrase\\"; }
static std::string equipo() {
    wchar_t w[128] = {}; DWORD n = sizeof w - sizeof(wchar_t);
    if (RegGetValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Cryptography", L"MachineGuid", RRF_RT_REG_SZ | 0x00010000 /* RRF_SUBKEY_WOW6464KEY */, nullptr, w, &n) == ERROR_SUCCESS && w[0]) return angosto(w);
    n = 127; return GetComputerNameW(w, &n) ? angosto(w) : "equipo";
}
std::string pegarTexto() {
    std::string s; if (!OpenClipboard(nullptr)) return s;
    if (HANDLE h = GetClipboardData(CF_UNICODETEXT)) if (auto* w = static_cast<const wchar_t*>(GlobalLock(h))) { s = angosto(w); GlobalUnlock(h); }
    CloseClipboard(); return s;
}
void abrirPagina(const char* url) { ShellExecuteW(nullptr, L"open", ancho(url).c_str(), nullptr, nullptr, SW_SHOWNORMAL); }
#else
static FILE* abrirF(const std::string& r, const char* modo) { return std::fopen(r.c_str(), modo); }
static bool mover(const std::string& a, const std::string& b) { return std::rename(a.c_str(), b.c_str()) == 0; }
static void crearCarpeta(const std::string& c) { mkdir(c.c_str(), 0755); }
static std::string carpetaDatos() { const char* h = std::getenv("HOME"); return std::string(h ? h : "/tmp") + "/.antefrase/"; }
static std::string equipo() { char b[64] = {}; if (FILE* f = std::fopen("/etc/machine-id", "r")) { if (!std::fgets(b, sizeof b, f)) b[0] = 0; std::fclose(f); } return b[0] ? b : "equipo"; }
std::string pegarTexto() { return {}; }
void abrirPagina(const char*) {}
#endif

std::shared_ptr<Licencia> Licencia::compartida() {
    static std::mutex m; static std::weak_ptr<Licencia> w; const std::lock_guard<std::mutex> l(m);
    auto p = w.lock(); if (!p) { p = std::make_shared<Licencia>(); w = p; } return p;
}
Licencia::Licencia(std::string c) : dir(c.empty() ? carpetaDatos() : std::move(c)) { leer(); }
Licencia::~Licencia() {
    cerrar = true;
#ifdef _WIN32
    { const std::lock_guard<std::mutex> l(mx); if (pedido) { WinHttpCloseHandle(pedido); pedido = nullptr; } } // corta la espera
#endif
    if (hilo.joinable()) hilo.join();
}

std::string Licencia::firma(const std::string& clave) { static const std::string id = equipo(); return sha256(clave + "|" + id + "|antefrase-previa-1"); }
std::string Licencia::guardada() const {
    FILE* f = abrirF(archivo(), "rb"); if (!f) return {};
    char b[512]; const size_t n = std::fread(b, 1, sizeof b, f); std::fclose(f);
    const std::string s(b, n); const size_t k = s.find('\n'); if (k == std::string::npos || k == 0) return {};
    const std::string c = s.substr(0, k); return s.substr(k + 1) == firma(c) ? c : std::string();
}
void Licencia::leer() { ok = !guardada().empty(); }

void Licencia::pedir(const std::string& clave) {
    if (ocupada.exchange(true)) return;
    if (hilo.joinable()) hilo.join();
    ultimo = lNada;
    try { hilo = std::thread([this, clave] { ultimo = activar(clave, [this](const std::string& c, bool contar) { return consultar(c, contar); }); ocupada = false; }); }
    catch (...) { ultimo = lSinConexion; ocupada = false; }
}

Licencia::Resultado Licencia::activar(const std::string& cruda, const Consulta& consulta) {
    std::string clave; for (char c : cruda) if (std::isalnum(uint8_t(c)) || c == '-') clave += char(std::toupper(uint8_t(c)));
    if (clave.empty()) return lVacia;
    leer(); if (ok && guardada() == clave) return lActivada;           // ya está en este equipo: no gasta otro lugar

    auto evaluar = [&](bool contar) {
        const Respuesta r = consulta(clave, contar); if (r.codigo == 0) return lSinConexion;
        auto v = valores(r.cuerpo); if (r.codigo >= 500 || !v.count("success")) return lServidor;
        if (v["success"] != "true") return lInvalida;
        if (v["purchase.refunded"] == "true" || v["purchase.chargebacked"] == "true" || (v["purchase.disputed"] == "true" && v["purchase.dispute_won"] != "true")) return lDevuelta;
        if (!v.count("uses")) return lServidor;
        return std::atoi(v["uses"].c_str()) <= (contar ? kEquipos : kEquipos - 1) ? lActivada : lSinLugar;
    };
    if (const Resultado r = evaluar(false); r != lActivada) return r;  // primero sólo pregunta: un rechazo no gasta un lugar

    const std::string tmp = archivo() + ".tmp"; crearCarpeta(dir.substr(0, dir.size() - 1));
    { FILE* f = abrirF(tmp, "wb"); if (!f) return lNoGuardo; const std::string s = clave + "\n" + firma(clave); const bool bien = std::fwrite(s.data(), 1, s.size(), f) == s.size(); if (std::fclose(f) != 0 || !bien) return lNoGuardo; }
    if (const Resultado r = evaluar(true); r != lActivada) { std::remove(tmp.c_str()); return r; }
    if (!mover(tmp, archivo())) return lNoGuardo;
    leer(); return ok ? lActivada : lNoGuardo;
}

Licencia::Respuesta Licencia::consultar(const std::string& clave, bool contar, const wchar_t* servidor, int puerto, bool segura) {
    Respuesta r;
#ifdef _WIN32
    std::string prod; for (const char* p = kProducto; *p; ++p) if (*p == '=') prod += "%3D"; else prod += *p;
    const std::string datos = "product_id=" + prod + "&license_key=" + clave + "&increment_uses_count=" + (contar ? "true" : "false");
    HINTERNET s = WinHttpOpen(L"Antefrase/0.1", 4 /* AUTOMATIC_PROXY */, nullptr, nullptr, 0);
    if (!s) s = WinHttpOpen(L"Antefrase/0.1", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, nullptr, nullptr, 0);
    if (!s) return r;
    WinHttpSetTimeouts(s, 10000, 10000, 10000, 12000);
    HINTERNET c = WinHttpConnect(s, servidor, INTERNET_PORT(puerto), 0);
    HINTERNET q = c ? WinHttpOpenRequest(c, L"POST", L"/v2/licenses/verify", nullptr, nullptr, nullptr, segura ? WINHTTP_FLAG_SECURE : 0) : nullptr;
    if (q) {
        { const std::lock_guard<std::mutex> l(mx); if (cerrar) { WinHttpCloseHandle(q); q = nullptr; } else pedido = q; }
        if (q && WinHttpSendRequest(q, L"Content-Type: application/x-www-form-urlencoded\r\n", DWORD(-1), const_cast<char*>(datos.data()), DWORD(datos.size()), DWORD(datos.size()), 0) && WinHttpReceiveResponse(q, nullptr)) {
            DWORD k = 0, n = sizeof k; if (WinHttpQueryHeaders(q, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &k, &n, nullptr)) r.codigo = int(k);
            char b[4096]; while (r.cuerpo.size() < (1u << 20) && WinHttpReadData(q, b, sizeof b, &n) && n) r.cuerpo.append(b, n);
        }
        const std::lock_guard<std::mutex> l(mx); if (pedido) { WinHttpCloseHandle(pedido); pedido = nullptr; }
    }
    if (c) WinHttpCloseHandle(c);
    WinHttpCloseHandle(s);
#elif defined(AF_LICENCIA_FALSA) // sólo en la compilación de prueba para Linux
    (void)servidor; (void)puerto; (void)segura; (void)contar;
    if (clave == "PRUEBA-OK") r = {200, R"({"success":true,"uses":1,"purchase":{"refunded":false}})"}; else r = {404, R"({"success":false})"};
#else
    (void)clave; (void)contar; (void)servidor; (void)puerto; (void)segura;
#endif
    return r;
}

const char* Licencia::mensaje(Resultado r) {
    switch (r) {
    case lNada: return "";
    case lActivada: return "Listo, Antefrase quedó activado en este equipo.";
    case lVacia: return "Pegá la clave que te llegó con la compra.";
    case lInvalida: return "Esa clave no existe. Copiala de nuevo del mail de Gumroad.";
    case lDevuelta: return "Esa compra fue devuelta o está en disputa, así que la clave ya no sirve.";
    case lSinLugar: return "Esa clave ya se usó en 3 equipos. Respondé el mail de la compra y lo vemos.";
    case lSinConexion: return "No pude conectarme. Revisá internet (o el firewall) y probá de nuevo.";
    case lServidor: return "Gumroad no respondió bien. Probá de nuevo en un rato.";
    case lNoGuardo: return "No pude guardar la activación. Revisá los permisos de tu usuario.";
    }
    return "";
}

} // namespace af
