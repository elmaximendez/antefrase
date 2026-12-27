// Pruebas de la activación con un Gumroad de mentira. Con un argumento (puerto) prueba además la consulta real por HTTP (Windows o Wine).
#include "../Licencia.hpp"
#include <cstdio>
#include <cstdlib>
#ifndef _WIN32
#include <sys/stat.h>
#include <unistd.h>
#endif
using namespace af; using L = Licencia;
static int malas = 0;
#define OK(c, m) do { const bool k = (c); if (!k) ++malas; std::printf("%s %s\n", k ? "ok   " : "FALLA", m); } while (0)
int main(int argc, char** argv) {
    OK(sha256("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad" && sha256("") == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855", "SHA-256 contra los valores publicados");
    OK(sha256(std::string(119, 'a')) == "31eba51c313a5c08226adf18d4a359cfdfd8d2e816b13f4af952f7ea6584dcfb", "SHA-256 de dos bloques");
    const std::string dir = argc > 2 ? argv[2] : "./lic-prueba/"; std::remove((dir + "licencia.txt").c_str());
    {
        L a(dir), b(dir); int usos = 0, consultas = 0; bool existe = true, red = true; std::string compra = R"("refunded":false,"chargebacked":false,"disputed":false,"dispute_won":false)";
        auto g = [&](const std::string&, bool contar) -> L::Respuesta { ++consultas; if (!red) return {}; if (!existe) return {404, R"({"success":false,"message":"no"})"}; if (contar) ++usos;
            return {200, "{\"success\":true,\"uses\":" + std::to_string(usos) + ",\"purchase\":{\"product_name\":\"x \\\"refunded\\\":true {[\"," + compra + ",\"variants\":\"\",\"custom_fields\":[\"a\",{\"refunded\":true}]}}"}; };
        OK(!a.activa(), "sin archivo no está activa");
        OK(a.activar(" \n", g) == L::lVacia && consultas == 0, "clave vacía: ni pregunta");
        existe = false; OK(a.activar("MALA", g) == L::lInvalida && !a.activa(), "clave que no existe"); existe = true;
        red = false; OK(a.activar("AAAA-BBBB", g) == L::lSinConexion && !a.activa(), "sin internet"); red = true;
        OK(a.activar("AAAA-BBBB", [](const std::string&, bool) -> L::Respuesta { return {502, "<html>"}; }) == L::lServidor, "respuesta rota");
        OK(a.activar("AAAA-BBBB", [](const std::string&, bool) -> L::Respuesta { return {200, "{\"success\":true,\"uses\":0,\"purch"}; }) == L::lServidor, "respuesta cortada");
        const std::string limpia = compra; compra = R"("refunded":true)"; OK(a.activar("AAAA-BBBB", g) == L::lDevuelta, "compra devuelta");
        compra = R"("disputed":true,"dispute_won":false)"; OK(a.activar("AAAA-BBBB", g) == L::lDevuelta, "en disputa"); compra = limpia;
        usos = 3; OK(a.activar("AAAA-BBBB", g) == L::lSinLugar && usos == 3 && !a.activa(), "cuarto equipo: no entra ni suma usos");
        usos = 2; OK(a.activar(" aaaa-bbbb\r\n", g) == L::lActivada && a.activa() && usos == 3, "tercer equipo: entra");
        const int c = consultas; OK(a.activar("AAAA-BBBB", g) == L::lActivada && consultas == c, "reactivar no gasta otro lugar");
        b.leer(); OK(b.activa(), "otra ventana se entera"); L d(dir); OK(d.activa() && consultas == c, "al volver a abrir sigue activa, sin internet");
        if (FILE* f = std::fopen(a.archivo().c_str(), "wb")) { std::fputs("AAAA-BBBB\n0000", f); std::fclose(f); } a.leer(); OK(!a.activa(), "un archivo de otro equipo no sirve");
        std::remove(a.archivo().c_str());
    }
#ifdef _WIN32
    if (argc > 1) { L l(dir); const auto r = l.consultar("AAAA-BBBB", false, L"127.0.0.1", std::atoi(argv[1]), false); OK(r.codigo == 404 && r.cuerpo.find("success") != std::string::npos, "consulta por HTTP: lee el cuerpo aunque sea 404");
        const auto s = l.consultar("AAAA-BBBB", false, L"127.0.0.1", 9, false); OK(s.codigo == 0, "puerto cerrado: sin conexión"); }
#endif
    std::printf("%d fallas\n", malas); return malas;
}
