// Activación con la clave que entrega Gumroad al comprar. Mismo esquema que CULPABLE y MIXMATE Pro:
// la clave se verifica una sola vez por internet y queda guardada en esta computadora, firmada. Después no se conecta más.
// Sin licencia el audio pasa intacto y la ventana muestra la pantalla de activación.
//
// La firma frena la trampa fácil, copiar o editar el archivo. Este código es público: nada de lo que hay acá es secreto.
#pragma once
#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

namespace af { namespace lic {

constexpr const char* URL_COMPRAR = "https://melodist4284.gumroad.com/l/antefrase";
constexpr const char* PRODUCTO = "3Q56B-shyJCZCxn6XmEpjg=="; // Antefrase en Gumroad
constexpr int MAX_COMPUTADORAS = 3;
constexpr int ESPERA_MS = 15000;

enum Resultado {
    rOk,
    rNoExiste,      // Gumroad no la conoce: mal copiada o de otro producto
    rDevuelta,      // reembolso, contracargo o disputa
    rSinLugar,      // ya se usó en todas las computadoras permitidas
    rSinConexion,
    rErrorServidor, // Gumroad contestó algo raro
    rNoSeGuardo     // la clave vale, pero no se pudo escribir el archivo: sirve hasta cerrar el host
};

struct Respuesta { int estado = 0; std::string cuerpo; }; // estado 0: no hubo conexión

std::string sha256(const std::string& d);                              // 32 bytes crudos
std::string hmacSha256(const std::string& clave, const std::string& mensaje); // en hexadecimal
std::string normalizar(const std::string& escrita);                    // sin espacios ni saltos, en mayúsculas
std::string cuerpoPedido(const std::string& clave, bool sumarUso);
Resultado leerRespuesta(const Respuesta& r, bool mirarUsos);
std::string armar(const std::string& clave, const std::string& maquina); // lo que se guarda en el archivo
bool esValida(const std::string& archivo, const std::string& maquina);
std::string idMaquina();                                               // no se manda a ningún lado: sólo entra en la firma
std::string rutaArchivo();
void abrirWeb(const char* url);
std::string leerPortapapeles();

// Un POST que se puede cortar desde otro hilo
class Conexion {
public:
    Respuesta enviar(const std::string& cuerpo, const char* servidor = "api.gumroad.com", int puerto = 443, bool https = true);
    void cortar();
private:
    std::mutex m; void* pedido = nullptr; bool cortada = false;
    bool anotar(void* p); void soltar();
};

class Gestor {
public:
    using Pedido = std::function<Respuesta(const std::string& cuerpo)>;
    static std::shared_ptr<Gestor> compartido();            // uno solo para todas las instancias del plugin
    Gestor(std::string archivo, std::string maquina, Pedido pedido = {});
    ~Gestor();

    bool activa() const noexcept { return licenciada.load(std::memory_order_relaxed); } // se puede llamar desde el audio
    bool activar(const std::string& escrita);               // falso si está vacía o ya hay una activación en curso
    bool ocupado() const noexcept { return trabajando.load(); }
    unsigned terminadas() const noexcept { return cuenta.load(); }
    Resultado ultimo() const noexcept { return Resultado(resultado.load()); }
    void releer();                                          // por si se activó desde otro programa

private:
    const std::string archivo, maquina; Pedido pedido; Conexion con; std::thread hilo;
    std::atomic<bool> licenciada{false}, trabajando{false}, salir{false};
    std::atomic<unsigned> cuenta{0}; std::atomic<int> resultado{0};
    Resultado consultar(const std::string& clave);
};

}} // namespace af::lic
