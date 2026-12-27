// Pruebas de la activación con un Gumroad falso. Linux: g++ -std=c++17 test/licencia.cpp Licencia.cpp -pthread
// En Windows, "licencia.exe red <puerto>" prueba además la conexión de verdad contra un servidor local.
#include "../Licencia.hpp"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
using namespace af::lic;
static int mal = 0;
#define VER(c) do { if (!(c)) { std::printf("FALLA linea %d: %s\n", __LINE__, #c); ++mal; } } while (0)
static std::string ok(const char* usos, const char* mas = "") { return std::string("{\"success\":true,\"uses\":") + usos + ",\"purchase\":{\"product_id\":\"" + PRODUCTO + "\",\"custom_fields\":{\"refunded\":true},\"full_name\":\"a \\\"refunded\\\":true, \\u00e1\",\"variants\":[1,{\"x\":[]}],\"refunded\":false,\"chargebacked\":false,\"disputed\":false,\"dispute_won\":false" + mas + "}}"; }
static void esperar(Gestor& g) { while (g.ocupado() || !g.terminadas()) std::this_thread::sleep_for(std::chrono::milliseconds(1)); }

int main(int argc, char** argv) {
    // SHA-256 (FIPS 180-4) y HMAC (RFC 4231, casos 1, 2 y 6)
    VER(hmacSha256(std::string(20, 0x0b), "Hi There") == "b0344c61d8db38535ca8afceaf0bf12b881dc200c9833da726e9376c2e32cff7");
    VER(hmacSha256("Jefe", "what do ya want for nothing?") == "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843");
    VER(hmacSha256(std::string(131, char(0xaa)), "Test Using Larger Than Block-Size Key - Hash Key First") == "60e431591ee0b67f0d8a26aacbf5b77f8e0bc6213728c5140546040f0ee37f54");

    VER(normalizar("  ab12-cd34 \r\n") == "AB12-CD34"); VER(normalizar(" \n").empty());
    VER(cuerpoPedido("AB-1", false) == "product_id=3Q56B-shyJCZCxn6XmEpjg%3D%3D&license_key=AB-1&increment_uses_count=false");

    VER(leerRespuesta({0, ""}, true) == rSinConexion); VER(leerRespuesta({404, "{}"}, true) == rNoExiste); VER(leerRespuesta({500, ""}, true) == rErrorServidor);
    VER(leerRespuesta({200, ok("0")}, true) == rOk); VER(leerRespuesta({200, ok("2")}, true) == rOk); VER(leerRespuesta({200, ok("3")}, true) == rSinLugar); VER(leerRespuesta({200, ok("3")}, false) == rOk);
    for (const char* k : {"refunded", "chargebacked", "disputed"}) { std::string s = ok("0"); const std::string a = std::string("\"") + k + "\":false"; s.replace(s.find(a), a.size(), std::string("\"") + k + "\":true"); VER(leerRespuesta({200, s}, true) == rDevuelta); }
    { std::string s = ok("0"); s.replace(s.find("\"disputed\":false"), 16, "\"disputed\":true"); s.replace(s.find("\"dispute_won\":false"), 19, "\"dispute_won\":true"); VER(leerRespuesta({200, s}, true) == rOk); }
    { std::string s = ok("0"); s.replace(s.find(PRODUCTO), std::strlen(PRODUCTO), "otro"); VER(leerRespuesta({200, s}, true) == rNoExiste); }
    VER(leerRespuesta({200, "{\"success\":false,\"message\":\"x\"}"}, true) == rNoExiste);
    for (const char* s : {"", "<html>", "[]", "{\"success\":true}", "{\"success\":true,\"purchase\":", "{\"success\":true} sobra", "\"\\u12"}) VER(leerRespuesta({200, s}, true) == rErrorServidor);
    VER(leerRespuesta({200, std::string(100000, '[')}, true) == rErrorServidor);

    const std::string a = armar("CLAVE-1", "pc-1"); VER(esValida(a, "pc-1")); VER(!esValida(a, "pc-2")); VER(!esValida("", "pc-1"));
    { std::string b = a; b.replace(b.find("CLAVE-1"), 7, "CLAVE-2"); VER(!esValida(b, "pc-1")); }

    const std::string ruta = "prueba_licencia/a/licencia.txt"; std::remove(ruta.c_str());
    { Gestor g(ruta, "pc", [](const std::string&) { return Respuesta{404, "{}"}; }); VER(!g.activa()); VER(!g.activar("  ")); VER(g.activar("x")); esperar(g); VER(g.ultimo() == rNoExiste && !g.activa()); }
    { std::vector<std::string> p; Gestor g(ruta, "pc", [&](const std::string& c) { p.push_back(c); return Respuesta{200, ok("3")}; }); g.activar("x"); esperar(g); VER(g.ultimo() == rSinLugar && !g.activa()); VER(p.size() == 1); } // no gasta un uso
    { std::vector<std::string> p; Gestor g(ruta, "pc", [&](const std::string& c) { p.push_back(c); return Respuesta{200, ok("1")}; }); g.activar(" ab-1 "); esperar(g); VER(g.ultimo() == rOk && g.activa());
      VER(p.size() == 2 && p[0] == cuerpoPedido("AB-1", false) && p[1] == cuerpoPedido("AB-1", true)); }
    { Gestor g(ruta, "pc", [](const std::string&) { return Respuesta{}; }); VER(g.activa()); }       // la guardada alcanza, sin internet
    { Gestor g(ruta, "otra", [](const std::string&) { return Respuesta{}; }); VER(!g.activa()); }    // copiada a otra computadora, no
    { Gestor g("", "pc", [](const std::string&) { return Respuesta{200, ok("0")}; }); g.activar("x"); esperar(g); VER(g.ultimo() == rNoSeGuardo && g.activa()); }
    std::remove(ruta.c_str());

    if (argc > 2 && !std::strcmp(argv[1], "red")) {
        const int puerto = std::atoi(argv[2]);
        { Conexion c; const Respuesta r = c.enviar(cuerpoPedido("BUENA", true), "127.0.0.1", puerto, false); VER(r.estado == 200); VER(leerRespuesta(r, true) == rOk); }
        { Conexion c; VER(leerRespuesta(c.enviar(cuerpoPedido("MALA", false), "127.0.0.1", puerto, false), true) == rNoExiste); }
        { Conexion c; VER(c.enviar("", "127.0.0.1", 1, false).estado == 0); }
        { Conexion c; std::thread t([&] { std::this_thread::sleep_for(std::chrono::milliseconds(500)); c.cortar(); }); const auto t0 = std::chrono::steady_clock::now();
          VER(c.enviar(cuerpoPedido("LENTA", false), "127.0.0.1", puerto, false).estado == 0); const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(); std::printf("cortada a los %.1f s\n", s); VER(s < 12); t.join(); } // Windows la corta en el momento; Wine espera a que conteste el servidor (8 s)
        std::printf("id %s\narchivo %s\n", idMaquina().empty() ? "vacio" : "ok", rutaArchivo().c_str());
    }
    std::puts(mal ? "MAL" : "Todo bien"); return mal != 0;
}
