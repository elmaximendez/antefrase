#include "Licencia.hpp"
#include <cstdint>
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

namespace af { namespace lic {

// No cambiarla nunca después de publicar: todas las licencias guardadas dejarían de valer.
static const char* const FIRMA = "antefrase-yxc-7c1f0b52e9d84a3696d2f4a8b05e6c17";

// ---- SHA-256 y HMAC (FIPS 180-4, RFC 2104) ----
std::string sha256(const std::string& d) {
    static const uint32_t K[64] = {
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
        0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
        0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
        0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
    uint32_t h[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    std::string b = d; b += char(0x80); while (b.size() % 64 != 56) b += '\0';
    const uint64_t bits = uint64_t(d.size()) * 8; for (int i = 7; i >= 0; --i) b += char(bits >> (8 * i));
    auto rot = [](uint32_t x, int n) { return x >> n | x << (32 - n); };
    for (size_t o = 0; o < b.size(); o += 64) {
        uint32_t w[64]; for (size_t i = 0; i < 16; ++i) { w[i] = 0; for (size_t k = 0; k < 4; ++k) w[i] = w[i] << 8 | uint8_t(b[o + i * 4 + k]); }
        for (int i = 16; i < 64; ++i) w[i] = w[i - 16] + (rot(w[i - 15], 7) ^ rot(w[i - 15], 18) ^ w[i - 15] >> 3) + w[i - 7] + (rot(w[i - 2], 17) ^ rot(w[i - 2], 19) ^ w[i - 2] >> 10);
        uint32_t v[8]; std::memcpy(v, h, sizeof v);
        for (int i = 0; i < 64; ++i) {
            const uint32_t t1 = v[7] + (rot(v[4], 6) ^ rot(v[4], 11) ^ rot(v[4], 25)) + ((v[4] & v[5]) ^ (~v[4] & v[6])) + K[i] + w[i];
            const uint32_t t2 = (rot(v[0], 2) ^ rot(v[0], 13) ^ rot(v[0], 22)) + ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]));
            for (int k = 7; k > 0; --k) v[k] = v[k - 1];
            v[4] += t1; v[0] = t1 + t2;
        }
        for (int i = 0; i < 8; ++i) h[i] += v[i];
    }
    std::string r; for (uint32_t x : h) for (int i = 3; i >= 0; --i) r += char(x >> (8 * i)); return r;
}
std::string hmacSha256(const std::string& clave, const std::string& mensaje) {
    std::string k = clave.size() > 64 ? sha256(clave) : clave, a, b; k.resize(64, '\0');
    for (char c : k) { a += char(c ^ 0x36); b += char(c ^ 0x5c); }
    std::string r; char t[3]; for (unsigned char c : sha256(b + sha256(a + mensaje))) { std::snprintf(t, sizeof t, "%02x", unsigned(c)); r += t; } return r;
}

// ---- Lo mínimo de JSON: deja cada valor con su ruta, "purchase.refunded" = "true" ----
struct Json {
    std::map<std::string, std::string> v; const char* p; const char* f;
    static bool leer(const std::string& s, std::map<std::string, std::string>& o) { Json j; j.p = s.data(); j.f = j.p + s.size(); if (!j.valor("", 0)) return false; j.blancos(); o = std::move(j.v); return j.p == j.f; }
private:
    void blancos() { while (p < f && (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t')) ++p; }
    bool texto(std::string& o) {
        if (p >= f || *p != '"') return false;
        for (++p; p < f; ++p) {
            if (*p == '"') { ++p; return true; }
            if (*p != '\\') { o += *p; continue; }
            if (++p >= f) return false;
            if (*p == 'u') { if (f - p < 5) return false; const std::string h(p + 1, 4); const long c = std::strtol(h.c_str(), nullptr, 16); o += c > 0 && c < 128 ? char(c) : '?'; p += 4; } // el resto de Unicode no nos importa
            else o += *p == 'n' ? '\n' : *p == 't' ? '\t' : *p == 'r' ? '\r' : *p;
        }
        return false;
    }
    void poner(const std::string& r, const std::string& x) { v.emplace(r, x); }
    bool valor(const std::string& ruta, int hondo) {
        if (hondo > 32) return false;
        blancos(); if (p >= f) return false;
        if (*p == '"') { std::string s; if (!texto(s)) return false; poner(ruta, s); return true; }
        if (*p == '{' || *p == '[') {
            const bool ob = *p == '{'; const char fin = ob ? '}' : ']'; ++p; poner(ruta, ob ? "{}" : "[]"); blancos();
            if (p < f && *p == fin) { ++p; return true; }
            for (int i = 0;; ++i) {
                std::string k = std::to_string(i); blancos();
                if (ob) { k.clear(); if (!texto(k)) return false; blancos(); if (p >= f || *p++ != ':') return false; }
                if (!valor(ruta.empty() ? k : ruta + "." + k, hondo + 1)) return false;
                blancos(); if (p >= f) return false;
                if (*p == fin) { ++p; return true; }
                if (*p++ != ',') return false;
            }
        }
        const char* a = p; while (p < f && !std::strchr(",]} \n\r\t", *p)) ++p;
        if (p == a) return false;
        poner(ruta, std::string(a, p)); return true;
    }
};

// ---- La clave y la respuesta de Gumroad ----
std::string normalizar(const std::string& e) { std::string o; for (char c : e) { if (c >= 'a' && c <= 'z') c = char(c - 32); if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-') o += c; } return o; }
static std::string escapar(const std::string& s) { std::string o; char t[4]; for (unsigned char c : s) if ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '-' || c == '_' || c == '.') o += char(c); else { std::snprintf(t, sizeof t, "%%%02X", unsigned(c)); o += t; } return o; }
std::string cuerpoPedido(const std::string& clave, bool sumarUso) { return "product_id=" + escapar(PRODUCTO) + "&license_key=" + escapar(clave) + "&increment_uses_count=" + (sumarUso ? "true" : "false"); }

Resultado leerRespuesta(const Respuesta& r, bool mirarUsos) {
    if (r.estado == 0) return rSinConexion;
    if (r.estado == 404) return rNoExiste;
    if (r.estado != 200) return rErrorServidor;
    std::map<std::string, std::string> j; if (!Json::leer(r.cuerpo, j) || j[""] != "{}") return rErrorServidor;
    auto si = [&](const char* k) { const auto i = j.find(k); return i != j.end() && i->second == "true"; };
    if (!si("success")) return rNoExiste;
    if (j["purchase"] != "{}") return rErrorServidor;
    if (j["purchase.product_id"] != PRODUCTO) return rNoExiste;
    if (si("purchase.refunded") || si("purchase.chargebacked") || (si("purchase.disputed") && !si("purchase.dispute_won"))) return rDevuelta;
    if (mirarUsos && std::atoi(j["uses"].c_str()) >= MAX_COMPUTADORAS) return rSinLugar;
    return rOk;
}

// ---- El archivo ----
static std::string firmar(const std::string& clave, const std::string& maquina) { return hmacSha256(FIRMA, "Antefrase-1|" + clave + "|" + PRODUCTO + "|" + maquina); }
std::string armar(const std::string& clave, const std::string& maquina) { return "antefrase-licencia 1\nclave " + clave + "\nfirma " + firmar(clave, maquina) + "\n"; }
bool esValida(const std::string& t, const std::string& maquina) {
    std::string clave, firma; bool version = false;
    for (size_t i = 0; i < t.size();) {
        size_t f = t.find('\n', i); if (f == std::string::npos) f = t.size();
        std::string l = t.substr(i, f - i); if (!l.empty() && l.back() == '\r') l.pop_back();
        if (l == "antefrase-licencia 1") version = true; else if (l.compare(0, 6, "clave ") == 0) clave = l.substr(6); else if (l.compare(0, 6, "firma ") == 0) firma = l.substr(6);
        i = f + 1;
    }
    return version && !clave.empty() && firma == firmar(clave, maquina);
}

#ifdef _WIN32
static std::wstring ancho(const std::string& s) { const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0); std::wstring w(size_t(n), 0); if (n) MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), &w[0], n); return w; }
static std::string angosto(const std::wstring& w) { const int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), nullptr, 0, nullptr, nullptr); std::string s(size_t(n), 0); if (n) WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), &s[0], n, nullptr, nullptr); return s; }
static FILE* abrirF(const std::string& r, bool escribir) { return _wfopen(ancho(r).c_str(), escribir ? L"wb" : L"rb"); }
static void crearCarpeta(const std::string& r) { CreateDirectoryW(ancho(r).c_str(), nullptr); }
static constexpr char BARRA = '\\';

std::string idMaquina() {
    wchar_t g[128] = {}; DWORD n = sizeof g - sizeof(wchar_t);
    if (RegGetValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Cryptography", L"MachineGuid", RRF_RT_REG_SZ | RRF_SUBKEY_WOW6464KEY, nullptr, g, &n) == ERROR_SUCCESS && g[0]) return angosto(g);
    DWORD serie = 0; GetVolumeInformationW(L"C:\\", nullptr, 0, &serie, nullptr, nullptr, nullptr, 0); return "disco-" + std::to_string(serie);
}
std::string rutaArchivo() { wchar_t w[MAX_PATH] = {}; return FAILED(SHGetFolderPathW(nullptr, CSIDL_APPDATA | CSIDL_FLAG_CREATE, nullptr, 0, w)) ? std::string() : angosto(w) + "\\YXC\\Antefrase\\licencia.txt"; }
void abrirWeb(const char* url) { ShellExecuteW(nullptr, L"open", ancho(url).c_str(), nullptr, nullptr, SW_SHOWNORMAL); }
std::string leerPortapapeles() {
    if (!OpenClipboard(nullptr)) return {};
    std::string s; if (HANDLE h = GetClipboardData(CF_UNICODETEXT)) if (auto* w = static_cast<const wchar_t*>(GlobalLock(h))) { s = angosto(std::wstring(w, wcsnlen(w, GlobalSize(h) / sizeof(wchar_t)))); GlobalUnlock(h); }
    CloseClipboard(); return s;
}

bool Conexion::anotar(void* p) { std::lock_guard<std::mutex> l(m); if (cortada) return false; pedido = p; return true; }
void Conexion::soltar() { void* p; { std::lock_guard<std::mutex> l(m); p = pedido; pedido = nullptr; } if (p) WinHttpCloseHandle(p); }
void Conexion::cortar() { { std::lock_guard<std::mutex> l(m); cortada = true; } soltar(); } // cerrar el pedido hace volver a quien lo espera

Respuesta Conexion::enviar(const std::string& cuerpo, const char* servidor, int puerto, bool https) {
    Respuesta r;
    HINTERNET s = WinHttpOpen(L"Antefrase", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0); if (!s) return r;
    WinHttpSetTimeouts(s, ESPERA_MS, ESPERA_MS, ESPERA_MS, ESPERA_MS);
    HINTERNET c = WinHttpConnect(s, ancho(servidor).c_str(), INTERNET_PORT(puerto), 0);
    HINTERNET q = c ? WinHttpOpenRequest(c, L"POST", L"/v2/licenses/verify", nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, https ? WINHTTP_FLAG_SECURE : 0) : nullptr;
    if (q && !anotar(q)) { WinHttpCloseHandle(q); q = nullptr; }
    if (q) {
        DWORD no = WINHTTP_OPTION_REDIRECT_POLICY_NEVER; WinHttpSetOption(q, WINHTTP_OPTION_REDIRECT_POLICY, &no, sizeof no);
        if (WinHttpSendRequest(q, L"Content-Type: application/x-www-form-urlencoded\r\nAccept: application/json\r\n", DWORD(-1), const_cast<char*>(cuerpo.data()), DWORD(cuerpo.size()), DWORD(cuerpo.size()), 0) && WinHttpReceiveResponse(q, nullptr)) {
            DWORD e = 0, n = sizeof e; bool bien = WinHttpQueryHeaders(q, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &e, &n, WINHTTP_NO_HEADER_INDEX) != 0;
            char b[8192]; DWORD k = 0; while (bien && r.cuerpo.size() < (1u << 20)) { if (!WinHttpReadData(q, b, sizeof b, &k)) { bien = false; break; } if (!k) break; r.cuerpo.append(b, k); }
            if (bien) r.estado = int(e); // si se cortó a la mitad cuenta como sin conexión
        }
        soltar();
    }
    if (c) WinHttpCloseHandle(c);
    WinHttpCloseHandle(s); return r;
}
#else
// Fuera de Windows sólo se compila para probar la ventana: no se conecta
static FILE* abrirF(const std::string& r, bool escribir) { return std::fopen(r.c_str(), escribir ? "wb" : "rb"); }
static void crearCarpeta(const std::string& r) { mkdir(r.c_str(), 0755); }
static constexpr char BARRA = '/';
static std::string leerArchivo(const std::string& r);
std::string idMaquina() { return "linux-" + leerArchivo("/etc/machine-id"); }
std::string rutaArchivo() { const char* h = std::getenv("HOME"); return std::string(h ? h : "/tmp") + "/.config/YXC/Antefrase/licencia.txt"; }
void abrirWeb(const char*) {}
std::string leerPortapapeles() { return {}; }
bool Conexion::anotar(void*) { return false; }
void Conexion::soltar() {}
void Conexion::cortar() {}
Respuesta Conexion::enviar(const std::string&, const char*, int, bool) { return {}; }
#endif

static std::string leerArchivo(const std::string& r) { std::string s; if (FILE* f = r.empty() ? nullptr : abrirF(r, false)) { char b[4096]; const size_t n = std::fread(b, 1, sizeof b, f); s.assign(b, n); std::fclose(f); } return s; }
static bool escribirArchivo(const std::string& r, const std::string& t) {
    if (r.empty()) return false;
    for (size_t i = r.find(BARRA, 3); i != std::string::npos; i = r.find(BARRA, i + 1)) crearCarpeta(r.substr(0, i));
    FILE* f = abrirF(r, true); if (!f) return false;
    const bool ok = std::fwrite(t.data(), 1, t.size(), f) == t.size(); return std::fclose(f) == 0 && ok;
}

// ---- Gestor ----
std::shared_ptr<Gestor> Gestor::compartido() {
    // Se destruye con la última instancia del plugin, no al descargar la DLL: ahí ya no se puede esperar a un hilo
    static std::mutex m; static std::weak_ptr<Gestor> w; std::lock_guard<std::mutex> l(m);
    auto g = w.lock(); if (!g) { g = std::make_shared<Gestor>(rutaArchivo(), idMaquina()); w = g; } return g;
}
Gestor::Gestor(std::string a, std::string q, Pedido p) : archivo(std::move(a)), maquina(std::move(q)), pedido(std::move(p)) {
    if (!pedido) pedido = [this](const std::string& c) { return con.enviar(c); };
    releer();
}
Gestor::~Gestor() { salir = true; con.cortar(); if (hilo.joinable()) hilo.join(); }
void Gestor::releer() { if (!activa() && esValida(leerArchivo(archivo), maquina)) licenciada = true; }

bool Gestor::activar(const std::string& escrita) {
    const std::string clave = normalizar(escrita); if (clave.empty() || trabajando.exchange(true)) return false;
    if (hilo.joinable()) hilo.join(); // ya terminó: trabajando estaba en falso
    hilo = std::thread([this, clave] { resultado = int(consultar(clave)); trabajando = false; ++cuenta; });
    return true;
}
Resultado Gestor::consultar(const std::string& clave) {
    // Primero se mira si vale y si quedan computadoras, sin gastar un uso; recién después Gumroad lo suma
    Resultado r = leerRespuesta(pedido(cuerpoPedido(clave, false)), true); if (r != rOk) return r;
    if (salir) return rSinConexion;
    r = leerRespuesta(pedido(cuerpoPedido(clave, true)), false); if (r != rOk) return r;
    const bool guardada = escribirArchivo(archivo, armar(clave, maquina)); licenciada = true; return guardada ? rOk : rNoSeGuardo;
}

}} // namespace af::lic
