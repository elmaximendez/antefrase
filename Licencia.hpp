// Activación con la clave de Gumroad. Mismas reglas que Culpable: hasta 3 equipos por clave, internet sólo al activar,
// y sin activar el audio pasa intacto (un proyecto abierto en otro equipo nunca queda mudo).
#pragma once
#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
namespace af {

std::string sha256(const std::string& s);
std::string pegarTexto();                  // portapapeles
void abrirPagina(const char* url);

class Licencia {
public:
    static constexpr int kEquipos = 3;
    static constexpr const char* kProducto = "3Q56B-shyJCZCxn6XmEpjg==";
    static constexpr const char* kComprar = "https://melodist4284.gumroad.com/l/antefrase";
    enum Resultado { lNada, lActivada, lVacia, lInvalida, lDevuelta, lSinLugar, lSinConexion, lServidor, lNoGuardo };
    struct Respuesta { int codigo = 0; std::string cuerpo; };          // codigo 0: sin conexión
    using Consulta = std::function<Respuesta(const std::string& clave, bool contar)>;

    static std::shared_ptr<Licencia> compartida();                     // una por proceso, mientras haya un Antefrase abierto
    explicit Licencia(std::string carpeta = {});                       // vacía: la carpeta de datos del usuario
    ~Licencia();

    bool activa() const noexcept { return ok.load(std::memory_order_relaxed); }   // se puede leer desde el audio
    void leer();                                                       // vuelve a mirar el archivo
    void pedir(const std::string& clave);                              // activa en segundo plano
    bool trabajando() const noexcept { return ocupada; }
    Resultado resultado() const noexcept { return ultimo; }
    Resultado activar(const std::string& clave, const Consulta& c);    // bloquea
    Respuesta consultar(const std::string& clave, bool contar, const wchar_t* servidor = L"api.gumroad.com", int puerto = 443, bool segura = true);
    static const char* mensaje(Resultado r);
    std::string archivo() const { return dir + "licencia.txt"; }

private:
    static std::string firma(const std::string& clave);
    std::string guardada() const;                                      // la clave, si la firma es de este equipo
    std::string dir; std::atomic<bool> ok{false}, ocupada{false}, cerrar{false}; std::atomic<Resultado> ultimo{lNada};
    std::thread hilo; std::mutex mx; void* pedido = nullptr;
};
}
