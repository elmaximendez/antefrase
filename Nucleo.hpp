// Antefrase: captura, sincronía con el host, hilo de cálculo y estado del proyecto.
#pragma once
#include "Motor.hpp"
#include <atomic>
#include <chrono>
#include <mutex>
#include <thread>

namespace af {

struct Grabacion {
    std::vector<float> x; double sr = 48000; std::string nombre; float norma = 1; unsigned id = 0;
    std::vector<Frase> frases;
    bool enTema = false;                 // se capturó con el tema andando: sabemos dónde cae
    double beatIni = 0, bpm = 120;       // posición de la muestra 0, en negras
};
struct Marcas {
    double entrada = 0, fin = 1; int frase = 0; std::vector<double> cortes; int preset = 1;
    bool operator==(const Marcas& o) const { return entrada == o.entrada && fin == o.fin && frase == o.frase && cortes == o.cortes && preset == o.preset; }
};
enum Captura { capNada, capArmada, capGrabando, capLista };
enum Aviso { avNada, avSinVoz, avSalto, avArchivo, avGuardado, avLargo };

inline std::string b64(const std::vector<uint8_t>& d) {
    static const char* A = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"; std::string o; o.reserve(d.size() * 4 / 3 + 4);
    for (size_t i = 0; i < d.size(); i += 3) {
        const uint32_t v = uint32_t(d[i]) << 16 | (i + 1 < d.size() ? uint32_t(d[i + 1]) << 8 : 0) | (i + 2 < d.size() ? d[i + 2] : 0);
        o += A[v >> 18]; o += A[v >> 12 & 63]; o += i + 1 < d.size() ? A[v >> 6 & 63] : '='; o += i + 2 < d.size() ? A[v & 63] : '=';
    }
    return o;
}
inline std::vector<uint8_t> deb64(const char* s, size_t n) {
    std::vector<uint8_t> o; o.reserve(n * 3 / 4); uint32_t v = 0; int b = 0;
    for (size_t i = 0; i < n; ++i) {
        const char c = s[i]; int q = c >= 'A' && c <= 'Z' ? c - 'A' : c >= 'a' && c <= 'z' ? c - 'a' + 26 : c >= '0' && c <= '9' ? c - '0' + 52 : c == '+' ? 62 : c == '/' ? 63 : -1;
        if (q < 0) continue;
        v = v << 6 | uint32_t(q); b += 6; if (b >= 8) { b -= 8; o.push_back(uint8_t(v >> b & 255)); }
    }
    return o;
}

class Nucleo {
public:
    // ---- Lo que leen y escriben la pantalla y el host ----
    std::atomic<float> par[pCantidad];
    std::atomic<int> captura{capNada}, aviso{avNada}, oir{0};   // oir: 0 todo, 1 previa, 2 frase
    std::atomic<bool> loop{true}, sonando{false}, hostAnda{false};
    std::atomic<double> bpm{120}, srHost{48000}, cabezal{-1}; // cabezal: segundos desde que empieza la previa
    std::atomic<float> nivelEntrada{0};
    std::atomic<bool> claro{false};

    Nucleo() {
        const Ajustes a = ajustesDe(1, Ajustes());
        for (int i = 0; i < pCantidad; ++i) par[i].store(a.v[i]);
        cap.resize(size_t(48000 * SEG_CAP)); hilo = std::thread([this] { trabajar(); });
    }
    ~Nucleo() { salir = true; if (hilo.joinable()) hilo.join(); }

    Ajustes ajustes() const { Ajustes a; for (int i = 0; i < pCantidad; ++i) a.v[i] = par[i].load(std::memory_order_relaxed); return a; }
    void poner(int i, float v) { if (i < 0 || i >= pCantidad) return; v = std::max(def(i).min, std::min(def(i).max, v)); if (par[i].exchange(v) != v && i != pSalida) ++pedidoV; }

    std::shared_ptr<const Grabacion> grabacion() { std::lock_guard<std::mutex> l(m); return voz; }
    Marcas marcas() { std::lock_guard<std::mutex> l(m); return mar; }
    void ponerMarcas(const Marcas& q) { { std::lock_guard<std::mutex> l(m); mar = q; } ++pedidoV; }
    std::shared_ptr<const Resultado> resultado() { std::lock_guard<std::mutex> l(m); return listo; }
    unsigned version() const { return hechoV.load(); }
    bool calculando() const { return pedidoV.load() != hechoDe.load(); }

    static std::vector<double> cortesDe(const Grabacion& g, const Marcas& q, int corte) {
        if (corte == cMano) return q.cortes;
        std::vector<double> o;
        if (q.frase >= 0 && q.frase < int(g.frases.size())) for (double s : g.frases[size_t(q.frase)].sil) if (s > q.entrada + .03) o.push_back(s);
        return o;
    }

    // Carga una grabación nueva. Devuelve falso si no se escucha voz.
    bool cargar(std::vector<float> x, double sr, const std::string& nombre, bool enTema, double beatIni, double bpmCap) {
        auto g = std::make_shared<Grabacion>(); g->x = std::move(x); g->sr = sr; g->nombre = nombre; g->enTema = enTema; g->beatIni = beatIni; g->bpm = bpmCap;
        if (!preparar(*g)) return false;
        if (double(g->x.size()) > sr * SEG_MAX) { // se guarda adentro del proyecto: no conviene que pese de más
            g->x.resize(size_t(sr * SEG_MAX)); preparar(*g); aviso = avLargo;
            if (g->frases.empty()) return false;
        }
        Marcas q; q.entrada = g->frases[0].ini; q.fin = g->frases[0].fin;
        { std::lock_guard<std::mutex> l(m); q.preset = mar.preset; voz = g; mar = q; }
        if (ajustes().e(pCorte) == cMano) par[pCorte] = float(cSilabas);
        ++cambioVoz; ++pedidoV; return true;
    }
    unsigned vozV() const { return cambioVoz.load(); }

    void armar() { if (captura.load() == capNada) { aviso = avNada; capN = 0; huboVoz = false; callado = 0; picoCap = 0; captura = capArmada; } else cancelar(); }
    void cancelar() { if (captura.load() == capGrabando && huboVoz) captura = capLista; else captura = capNada; }
    void tocar() { if (!resultado()) return; pPos = 0; sonando = true; }
    void parar() { sonando = false; }

    // ---- Estado que se guarda en el proyecto ----
    std::string guardar() {
        std::shared_ptr<const Grabacion> g; Marcas q; { std::lock_guard<std::mutex> l(m); g = voz; q = mar; }
        // Todo en enteros: el punto o la coma decimal de Windows no lo pueden romper
        std::string s = "antefrase 1\npreset " + std::to_string(q.preset) + "\nclaro " + std::to_string(int(claro.load())) + "\n";
        auto us = [](double v) { return std::to_string((long long)std::llround(v * 1e6)); };
        s += "tempo " + us(bpm.load()) + "\n";
        if (g) {
            s += "sr " + us(g->sr) + "\ntema " + std::to_string(int(g->enTema)) + "\nbeat " + us(g->beatIni) + "\nbpm " + us(g->bpm) + "\nentrada " + us(q.entrada) + "\nfin " + us(q.fin) + "\nfrase " + std::to_string(q.frase) + "\n";
            for (double c : q.cortes) s += "corte " + us(c) + "\n";
            std::string n = g->nombre; for (char& c : n) if (c == '\n' || c == '\r') c = ' '; s += "nombre " + n + "\n";
            std::vector<uint8_t> d; d.reserve(g->x.size() * 3);
            for (float v : g->x) { const int32_t k = int32_t(std::lround(std::max(-1.f, std::min(1.f, v / 4)) * 8388607)); d.push_back(uint8_t(k)); d.push_back(uint8_t(k >> 8)); d.push_back(uint8_t(k >> 16)); }
            s += "voz " + b64(d) + "\n";
        }
        return s;
    }
    void abrir(const char* t) {
        if (!t || std::strncmp(t, "antefrase", 9) != 0) return;
        auto g = std::make_shared<Grabacion>(); Marcas q; bool hay = false;
        for (const char* p = t; *p;) {
            const char* f = std::strchr(p, '\n'); if (!f) f = p + std::strlen(p);
            const char* e = static_cast<const char*>(std::memchr(p, ' ', size_t(f - p)));
            if (e) {
                const std::string k(p, e); const char* v = e + 1; auto us = [&] { return double(std::strtoll(v, nullptr, 10)) / 1e6; };
                if (k == "preset") q.preset = std::max(0, std::min(int(presets().size()) - 1, std::atoi(v)));
                else if (k == "claro") claro = std::atoi(v) != 0;
                else if (k == "tempo") { const double t = us(); if (t > 20 && t < 400) bpm = t; }
                else if (k == "sr") g->sr = us(); else if (k == "tema") g->enTema = std::atoi(v) != 0; else if (k == "beat") g->beatIni = us(); else if (k == "bpm") g->bpm = us();
                else if (k == "entrada") q.entrada = us(); else if (k == "fin") q.fin = us(); else if (k == "frase") q.frase = std::atoi(v); else if (k == "corte") q.cortes.push_back(us());
                else if (k == "nombre") g->nombre.assign(v, f);
                else if (k == "voz") {
                    const auto d = deb64(v, size_t(f - v)); g->x.resize(d.size() / 3);
                    for (size_t i = 0; i < g->x.size(); ++i) { int32_t n = int32_t(d[i * 3]) | int32_t(d[i * 3 + 1]) << 8 | int32_t(d[i * 3 + 2]) << 16; if (n & 0x800000) n -= 0x1000000; g->x[i] = float(n) / 8388607.f * 4; }
                    hay = g->sr > 1000 && g->x.size() > 64;
                }
            }
            p = *f ? f + 1 : f;
        }
        if (hay) { preparar(*g); if (q.frase < 0 || q.frase >= int(g->frases.size())) q.frase = 0; }
        { std::lock_guard<std::mutex> l(m); if (hay) voz = g; else voz.reset(); mar = q; if (!hay) listo.reset(); }
        ++cambioVoz; ++pedidoV;
    }

    // ---- Audio (hilo de tiempo real: no reserva memoria ni espera a nadie) ----
    void activar(double sr) {
        if (captura.load() != capNada) captura = capNada;
        cap.resize(size_t(sr * SEG_CAP)); if (srHost.exchange(sr) != sr) ++pedidoV;
        g = 0; pos = NADIE; pg = 0;
        // Si el host cambia la frecuencia para exportar, se espera a que la previa esté lista
        for (int i = 0; i < 300 && calculando(); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }

    void procesar(const float* iL, const float* iR, float* oL, float* oR, long n, bool anda, bool hayBeat, double beat, double tempo) {
        const double sr = srHost.load(std::memory_order_relaxed);
        if (tempo > 20 && std::fabs(tempo - bpm.load(std::memory_order_relaxed)) > 1e-4) { bpm = tempo; ++pedidoV; }
        hostAnda = anda;
        float pk = 0; for (long i = 0; i < n; ++i) pk = std::max(pk, std::max(std::fabs(iL[i]), std::fabs(iR[i]))); nivelEntrada = pk;
        capturar(iL, iR, n, anda && hayBeat, beat, tempo, sr);
        if (oL != iL) std::memcpy(oL, iL, size_t(n) * sizeof(float));
        if (oR != iR) std::memcpy(oR, iR, size_t(n) * sizeof(float));

        // Toma el último cálculo si nadie lo está tocando; el anterior se funde y lo libera el otro hilo
        if (nuevo.load(std::memory_order_acquire) && !viejo) { if (m.try_lock()) { viejo = std::move(actual); actual = std::move(paraAudio); nuevo = false; m.unlock(); fund = 1; } }
        if (viejo && fund <= 0) { if (!basura && m.try_lock()) { if (!basura) basura = std::move(viejo); m.unlock(); } }

        const double vol = std::pow(10, par[pSalida].load(std::memory_order_relaxed) / 20), paso = 1 / (.004 * sr); double cab = -1;
        const Resultado* R = actual.get();
        const bool sirve = R && std::fabs(R->sr - sr) < .5;
        // Previa en su lugar del tema
        bool toca = false;
        if (sirve && anda && hayBeat && enTema.load(std::memory_order_relaxed) && captura.load(std::memory_order_relaxed) == capNada) {
            const double ideal = double(R->T) - (beatEntrada.load(std::memory_order_relaxed) - beat) * 60 / tempo * sr;
            if (ideal > -double(n) && ideal < double(R->l.size())) { if (pos == NADIE || std::fabs(ideal - double(pos)) > 48) { pos = red(ideal); g = pos <= 0 ? 1 : 0; } toca = pos < R->T; cab = double(pos) / sr; }
            else if (g <= 0) pos = NADIE;
        }
        if (R && (toca || g > 0) && pos != NADIE) {
            for (long i = 0; i < n; ++i, ++pos) {
                g = std::max(0., std::min(1., g + (toca ? paso : -paso)));
                if (pos >= 0 && pos < R->T) mezclar(R, pos, g * vol, oL[i], oR[i]);
            }
            if (!toca && g <= 0) pos = NADIE;
        } else if (pos != NADIE) pos += n;

        // Escucha desde la pantalla, con el tema parado
        if (anda && sonando.load(std::memory_order_relaxed)) sonando = false;
        const bool esc = sirve && sonando.load(std::memory_order_relaxed);
        if (R && (esc || pg > 0)) {
            const int q = oir.load(std::memory_order_relaxed); const long N = long(R->l.size()), a = q == 2 ? R->T : 0, b = q == 1 ? R->T : N;
            const double comp = 240 / R->bpm * sr; const bool lp = loop.load(std::memory_order_relaxed);
            const long lar = !lp ? b - a : q == 1 ? R->T : q == 2 ? long(std::ceil(double(N - a) / comp - .02) * comp) : R->T + long(std::ceil(double(N - R->T) / comp - .02) * comp);
            long p = pPos.load(std::memory_order_relaxed);
            for (long i = 0; i < n; ++i) {
                pg = std::max(0., std::min(1., pg + (esc ? paso * 2 : -paso)));
                if (p >= std::max(lar, 1L)) { if (lp) p = 0; else { sonando = false; pg = 0; break; } }
                const long k = a + p; if (k < b) mezclar(R, k, pg * (k < R->T ? vol : 1), oL[i], oR[i]);
                ++p;
            }
            pPos = p; if (esc) cab = double(a + p) / sr;
        }
        cabezal = cab;
        if (viejo && fund > 0 && !(toca || g > 0 || pg > 0)) fund = 0;
    }

private:
    static constexpr double SEG_CAP = 32, SEG_MAX = 30;
    static constexpr long NADIE = -2000000000L;
    std::mutex m;
    std::shared_ptr<const Grabacion> voz; Marcas mar;
    std::shared_ptr<const Resultado> listo, paraAudio, basura, actual, viejo;
    std::atomic<bool> nuevo{false}, salir{false}, enTema{false};
    std::atomic<unsigned> pedidoV{1}, hechoDe{0}, hechoV{0}, cambioVoz{0};
    std::atomic<double> beatEntrada{0};
    std::atomic<long> pPos{0};
    std::thread hilo; unsigned ids = 0;
    // Sólo audio
    double g = 0, pg = 0, fund = 0; long pos = NADIE;
    std::vector<float> cap; long capN = 0; bool huboVoz = false; double callado = 0, capBeat = 0, beatEsp = 0, capTempo = 120, picoCap = 0, suena = 0;

    void mezclar(const Resultado* R, long p, double gan, float& l, float& d) {
        float a = R->l[size_t(p)], b = R->d[size_t(p)];
        if (viejo && fund > 0) { // fundido corto entre el sonido anterior y el nuevo
            const float f = float(fund); float c = 0, e = 0; if (p < long(viejo->l.size()) && viejo->T == R->T) { c = viejo->l[size_t(p)]; e = viejo->d[size_t(p)]; }
            a = a * (1 - f) + c * f; b = b * (1 - f) + e * f; fund = std::max(0., fund - 1 / (.012 * R->sr));
        }
        l += float(a * gan); d += float(b * gan);
    }

    void capturar(const float* L, const float* D, long n, bool anda, double beat, double tempo, double sr) {
        const int est = captura.load(std::memory_order_relaxed);
        if (est != capArmada && est != capGrabando) return;
        if (!anda) { if (est == capGrabando) captura = huboVoz ? capLista : capArmada; return; }
        if (est == capArmada) { capN = 0; capBeat = beat; capTempo = tempo; huboVoz = false; callado = 0; picoCap = 0; suena = 0; captura = capGrabando; }
        else if (std::fabs(beat - beatEsp) > .06) { // la posición saltó: bucle de Pattern o el usuario movió el cursor
            if (huboVoz && suena > .15) { captura = capLista; return; }
            aviso = avSalto; capN = 0; capBeat = beat; capTempo = tempo; huboVoz = false; callado = 0; picoCap = 0; suena = 0;
        }
        beatEsp = beat + double(n) * tempo / 60 / sr;
        const long tope = long(cap.size());
        if (!huboVoz && capN > long(sr * 2)) { const long deja = long(sr), tira = capN - deja; std::memmove(cap.data(), cap.data() + tira, size_t(deja) * sizeof(float)); capN = deja; capBeat += double(tira) * capTempo / 60 / sr; }
        double s = 0; for (long i = 0; i < n && capN < tope; ++i) { const float v = (L[i] + D[i]) * .5f; cap[size_t(capN++)] = v; s += double(v) * v; }
        const double rms = std::sqrt(s / double(std::max(1L, n))), dt = double(n) / sr;
        picoCap = std::max(picoCap, rms);
        if (rms > .01) { suena += dt; if (suena > .04) huboVoz = true; callado = 0; }
        else if (huboVoz && rms < std::max(.0025, picoCap * .05)) callado += dt;
        if ((huboVoz && callado > .8) || capN >= tope) captura = capLista;
    }

    bool preparar(Grabacion& q) {
        q.frases = analizar(q.x, q.sr); q.norma = .001f; for (float v : q.x) q.norma = std::max(q.norma, std::fabs(v)); q.id = ++ids; return !q.frases.empty();
    }

    void trabajar() {
        Motor motor; std::vector<float> xr; unsigned idr = 0; double srr = 0;
        while (!salir) {
            if (captura.load() == capLista) {
                const double sr = srHost.load(); std::vector<float> x(cap.begin(), cap.begin() + std::min(capN, long(cap.size())));
                const double b = capBeat, t = capTempo; const bool ok = cargar(std::move(x), sr, "Captura de la pista", true, b, t);
                if (!ok) aviso = avSinVoz; else if (aviso.load() == avSalto) aviso = avNada;
                captura = capNada;
            }
            const unsigned v = pedidoV.load();
            if (v != hechoDe.load()) {
                std::shared_ptr<const Grabacion> g2; Marcas q; { std::lock_guard<std::mutex> l(m); g2 = voz; q = mar; }
                const double sr = srHost.load();
                if (g2) {
                    if (idr != g2->id || srr != sr) { xr = remuestrear(g2->x, g2->sr, sr); idr = g2->id; srr = sr; ++vuelta; }
                    Pedido P; P.a = ajustes(); P.bpm = std::max(30., std::min(300., bpm.load())); P.entrada = q.entrada; P.fin = q.fin; P.cortes = cortesDe(*g2, q, P.a.e(pCorte));
                    auto R = motor.render(xr, sr, P, vuelta); std::shared_ptr<const Resultado> tirar;
                    { std::lock_guard<std::mutex> l(m); if (voz == g2) { listo = R; tirar = std::move(paraAudio); paraAudio = R; enTema = g2->enTema; beatEntrada = g2->beatIni + q.entrada * g2->bpm / 60; nuevo.store(true, std::memory_order_release); } }
                } else { std::lock_guard<std::mutex> l(m); listo.reset(); enTema = false; }
                hechoDe = v; ++hechoV;
            }
            { std::shared_ptr<const Resultado> t; std::lock_guard<std::mutex> l(m); t = std::move(basura); }
            std::this_thread::sleep_for(std::chrono::milliseconds(8));
        }
    }
    unsigned vuelta = 0;
};

} // namespace af
