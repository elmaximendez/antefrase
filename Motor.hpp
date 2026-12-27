// Antefrase: motor de sonido. No depende del framework ni del sistema.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace af {

constexpr double PI2 = 6.283185307179586;

// ---- Parámetros -------------------------------------------------------------------------------------------------

enum Param {
    pCompases, pCorte, pDiv, pAcelera, pOrden,
    pNivelCortes, pGate, pDesde, pReves, pDens, pSwing, pCortesOn,
    pCar, pToma, pNivelRev, pCurva, pBrillo, pAncho, pEnvio, pRevOn,
    pFiltro, pTono, pCrece, pMovOn,
    pSemilla, pSalida, pCantidad
};
enum { cSilabas, cGrilla, cMano, cAzar };
enum { oPrimero, oAvanza, oVuelve, oAzar };
enum { tSilaba, tTiempo, tFrase };

struct DefParam { const char* simbolo; const char* nombre; float min, max, def; const char* unidad; const char* opciones; };
inline const DefParam& def(int i) {
    static const DefParam D[pCantidad] = {
        {"compases", "Compases de previa", 0, 2, 1, "", "1/2|1|2"},
        {"corte", "Cortar por", 0, 3, 0, "", "Silabas|Grilla|A mano|Azar"},
        {"division", "Division", 0, 5, 3, "", "1/4|1/8|1/8T|1/16|1/16T|1/32"},
        {"acelera", "Acelerar", 0, 1, 0, "", "No|Si"},
        {"orden", "Que pedazo suena", 0, 3, 0, "", "Primero|Avanza|Vuelve|Azar"},
        {"nivelcortes", "Cortes: Nivel", 0, 120, 0, "%", nullptr},
        {"largo", "Cortes: Largo", 15, 100, 90, "%", nullptr},
        {"desde", "Cortes: Desde", 0, 90, 0, "%", nullptr},
        {"alreves", "Cortes: Al reves", 0, 100, 0, "%", nullptr},
        {"densidad", "Cortes: Densidad", 5, 100, 100, "%", nullptr},
        {"swing", "Cortes: Swing", 0, 100, 0, "%", nullptr},
        {"corteson", "Cortes: Encendido", 0, 1, 1, "", "No|Si"},
        {"caracter", "Reverb: Caracter", 0, 2, 0, "", "Placa|Sala|Nube"},
        {"toma", "Reverb: Voz que lo alimenta", 0, 2, 0, "", "1a silaba|Un tiempo|Frase"},
        {"nivelrev", "Reverb: Nivel", 0, 140, 100, "%", nullptr},
        {"curva", "Reverb: Curva", 0, 100, 55, "%", nullptr},
        {"brillo", "Reverb: Brillo", 0, 100, 50, "%", nullptr},
        {"ancho", "Reverb: Ancho", 0, 100, 80, "%", nullptr},
        {"envio", "Reverb: Cortes al reverb", 0, 120, 0, "%", nullptr},
        {"revon", "Reverb: Encendido", 0, 1, 1, "", "No|Si"},
        {"filtro", "Movimiento: Filtro que abre", 0, 100, 0, "%", nullptr},
        {"tono", "Movimiento: Tono al arrancar", -24, 24, 0, "st", nullptr},
        {"crecida", "Movimiento: Crecida", 0, 100, 0, "%", nullptr},
        {"movon", "Movimiento: Encendido", 0, 1, 1, "", "No|Si"},
        {"semilla", "Variante", 1, 999, 1, "", nullptr},
        {"salida", "Salida de la previa", -24, 12, 0, "dB", nullptr},
    };
    return D[i];
}

struct Ajustes {
    float v[pCantidad];
    Ajustes() { for (int i = 0; i < pCantidad; ++i) v[i] = def(i).def; }
    int e(int p) const { return int(std::lround(v[p])); }
    bool on(int p) const { return v[p] > 0.5f; }
    double f(int p) const { return v[p]; }
};
inline double compasesDe(const Ajustes& a) { const int c = a.e(pCompases); return c == 0 ? 0.5 : c == 1 ? 1.0 : 2.0; }

// ---- Presets ----------------------------------------------------------------------------------------------------

struct Preset { const char* nombre; const char* texto; std::vector<std::pair<int, float>> v; };
inline const std::vector<Preset>& presets() {
    static const std::vector<Preset> P = {
        {"Succión", "Reverb inverso puro", {}},
        {"Acelerado", "La primera sílaba, cada vez más rápido", {{pAcelera, 1}, {pNivelCortes, 85}, {pNivelRev, 35}, {pCrece, 40}}},
        {"Tartamudo", "Repite el ataque y suelta la frase", {{pNivelCortes, 95}, {pNivelRev, 15}, {pDesde, 50}, {pGate, 70}}},
        {"Espejo", "Chops al revés que se enderezan", {{pNivelCortes, 90}, {pOrden, oVuelve}, {pDiv, 1}, {pReves, 60}, {pNivelRev, 25}}},
        {"Fantasma", "Chops adentro del reverb, con filtro que abre", {{pCompases, 2}, {pNivelCortes, 45}, {pOrden, oAzar}, {pDiv, 1}, {pEnvio, 90}, {pFiltro, 80}, {pNivelRev, 50}, {pCar, 2}, {pDens, 75}}},
        {"Cinta", "El tono sube hasta llegar a la nota", {{pNivelCortes, 90}, {pDiv, 1}, {pOrden, oAvanza}, {pTono, -14}, {pCrece, 50}, {pNivelRev, 20}}},
        {"Goteo", "Pedazos sueltos en tresillos, con aire", {{pNivelCortes, 70}, {pDiv, 2}, {pOrden, oAzar}, {pDens, 45}, {pEnvio, 45}, {pCar, 1}, {pNivelRev, 30}, {pCrece, 50}, {pGate, 80}}},
        {"Rulo", "Baja de una octava arriba en 1/16T", {{pNivelCortes, 80}, {pDiv, 4}, {pTono, 12}, {pDesde, 25}, {pGate, 75}, {pFiltro, 30}, {pNivelRev, 30}}},
    };
    return P;
}
// Todo lo que fija un preset (la salida queda como está)
inline Ajustes ajustesDe(int preset, const Ajustes& actual) {
    Ajustes a;
    for (const auto& q : presets()[size_t(preset)].v) a.v[q.first] = q.second;
    a.v[pSalida] = actual.v[pSalida];
    return a;
}

// ---- Utilidades --------------------------------------------------------------------------------------------------

struct Azar { // misma semilla, mismo resultado
    uint32_t s;
    explicit Azar(uint32_t semilla) : s(semilla) {}
    double operator()() {
        s += 0x6D2B79F5u;
        uint32_t t = (s ^ (s >> 15)) * (1u | s);
        t = (t + (t ^ (t >> 7)) * (61u | t)) ^ t;
        return double(t ^ (t >> 14)) / 4294967296.0;
    }
};
inline long red(double v) { return long(std::floor(v + 0.5)); }

struct Fft {
    std::map<size_t, std::vector<double>> tw;
    void operator()(std::vector<double>& re, std::vector<double>& im) {
        const size_t n = re.size();
        for (size_t i = 1, j = 0; i < n; ++i) {
            size_t b = n >> 1;
            for (; j & b; b >>= 1) j ^= b;
            j ^= b;
            if (i < j) { std::swap(re[i], re[j]); std::swap(im[i], im[j]); }
        }
        for (size_t len = 2; len <= n; len <<= 1) {
            const size_t h = len >> 1;
            auto& w = tw[len];
            if (w.empty()) {
                w.resize(len);
                for (size_t k = 0; k < h; ++k) { const double a = -PI2 * double(k) / double(len); w[k] = std::cos(a); w[h + k] = std::sin(a); }
            }
            const double *c = w.data(), *s = c + h;
            for (size_t i = 0; i < n; i += len) {
                double *pr = &re[i], *pi = &im[i], *qr = pr + h, *qi = pi + h;
                for (size_t k = 0; k < h; ++k) {
                    const double xr = qr[k] * c[k] - qi[k] * s[k], xi = qr[k] * s[k] + qi[k] * c[k];
                    qr[k] = pr[k] - xr; qi[k] = pi[k] - xi; pr[k] += xr; pi[k] += xi;
                }
            }
        }
    }
};

// ---- Análisis: frases y sílabas -----------------------------------------------------------------------------------

struct Frase { double ini = 0, fin = 0; std::vector<double> sil; };

inline std::vector<long> silabas(const std::vector<float>& e, long a, long b) {
    const long n = b - a + 1; const int g = 4;
    std::vector<float> s(size_t(std::max(1L, n)));
    for (long i = 0; i < n; ++i) {
        double v = 0, w = 0;
        for (int k = -g * 2; k <= g * 2; ++k) {
            const long j = a + i + k;
            if (j < 0 || j >= long(e.size())) continue;
            const double c = std::exp(-double(k * k) / (2 * g * g)); v += e[size_t(j)] * c; w += c;
        }
        s[size_t(i)] = float(20 * std::log10(v / w + 1e-5));
    }
    std::vector<long> out; double mx = s[0], mn = 1e9; long mi = 0, ult = 0; bool sub = true;
    for (long i = 1; i < n; ++i) {
        const double v = s[size_t(i)];
        if (sub) { if (v > mx) mx = v; else if (v < mx - 2.5) { sub = false; mn = v; mi = i; } }
        else if (v < mn) { mn = v; mi = i; }
        else if (v > mn + 2.5) { if (mi - ult >= 16 && n - mi >= 12) { out.push_back(a + mi); ult = mi; } sub = true; mx = v; }
    }
    return out;
}

inline std::vector<Frase> analizar(const std::vector<float>& x, double sr) {
    std::vector<Frase> fr;
    const long h = red(sr * .005), w = h * 2, N = long(x.size()), n = std::max(1L, N / h);
    std::vector<float> e(size_t(n), 0.f);
    for (long i = 0; i < n; ++i) {
        double s = 0; const long a = std::max(0L, i * h - w), b = std::min(N, i * h + w);
        for (long k = a; k < b; ++k) s += double(x[size_t(k)]) * x[size_t(k)];
        e[size_t(i)] = float(std::sqrt(s / double(std::max(1L, b - a))));
    }
    std::vector<float> o(e); std::sort(o.begin(), o.end());
    const double pico = o[size_t(double(n) * .98)], piso = o[size_t(double(n) * .08)];
    if (pico < 1e-4) return fr;
    const double u = std::max(pico * .06, std::min(piso * 3, pico * .25)), ub = std::max(pico * .018, std::min(piso * 2, pico * .2));
    const long cal = 90; // 0,45 s de silencio separan dos frases
    std::vector<std::pair<long, long>> tr; long a = -1, sil = 0;
    for (long i = 0; i < n; ++i) {
        if (e[size_t(i)] > u) { if (a < 0) a = i; sil = 0; }
        else if (a >= 0 && ++sil > cal) { tr.emplace_back(a, i - sil); a = -1; sil = 0; }
    }
    if (a >= 0) tr.emplace_back(a, n - 1 - sil);
    for (const auto& q : tr) {
        const long i0 = q.first, i1 = q.second;
        if (i1 - i0 < 12) continue;
        long i = i0; while (i > 0 && i0 - i < 16 && e[size_t(i - 1)] > ub) --i;
        long f = i1; while (f < n - 1 && f - i1 < 60 && e[size_t(f + 1)] > ub * .5) ++f;
        long m = std::max(0L, i * h - red(sr * .002)); const long lim = std::max(1L, m - red(sr * .004));
        for (long k = m; k > lim; --k) if (x[size_t(k - 1)] <= 0 && x[size_t(k)] > 0) { m = k; break; }
        Frase F; F.ini = double(m) / sr; F.fin = double(std::min(N, (f + 1) * h)) / sr;
        for (long k : silabas(e, i, i1)) F.sil.push_back(double(k * h) / sr);
        fr.push_back(std::move(F));
    }
    return fr;
}

// ---- Render -------------------------------------------------------------------------------------------------------

struct Pedido { Ajustes a; double bpm = 120, entrada = 0, fin = 1; std::vector<double> cortes; };
struct Bloque { double t, d; int i; bool rev; };
struct Resultado {
    std::vector<float> l, d;      // previa + frase, sin recortar
    long T = 0; double sr = 48000, bpm = 120;
    double entrada = 0, fin = 1;
    std::vector<Bloque> bloques;
    std::vector<std::pair<double, double>> ped;
    std::vector<float> picRev, picCh, picVoz;
    float pico = 0;
    double largoPrevia() const { return double(T) / sr; }
    double largoFrase() const { return double(long(l.size()) - T) / sr; }
};

inline double valorDiv(int d) { static const double V[6] = {1, .5, 1. / 3, .25, 1. / 6, .125}; return V[std::max(0, std::min(5, d))]; }

class Motor {
    struct Car { double f0, f1, hp; };
    Fft fft;
    std::string claveH, claveY;
    std::vector<double> hr, hi;
    std::vector<float> yL, yR;

    void cola(long N, size_t F, double sr, const Ajustes& a, double Ts) {
        static const Car C[3] = {{13000, 5200, 260}, {9000, 1800, 160}, {6000, 900, 120}};
        const Car& c = C[a.e(pCar)];
        const double rt = std::max(.12, Ts * .4 * std::pow(2, a.f(pCurva) / 100 * 3)), br = std::pow(2, (a.f(pBrillo) - 50) / 25), w = a.f(pAncho) / 100;
        Azar r(uint32_t(a.e(pSemilla) + 17));
        hr.assign(F, 0); hi.assign(F, 0);
        double a1 = 0, a2 = 0, b1 = 0, b2 = 0, ha = 0, hb = 0, kl = 0; const double kh = 1 - std::exp(-PI2 * c.hp / sr);
        for (long i = 0; i < N; ++i) {
            const double t = double(i) / sr;
            if (!(i & 63)) { const double f = std::min(sr * .45, c.f0 * br * std::pow(c.f1 / c.f0, std::min(1., t / rt))); kl = 1 - std::exp(-PI2 * f / sr); }
            const double g = std::exp(-6.9078 * t / rt) * std::min(1., t / .004);
            const double m = r() * 2 - 1, s = r() * 2 - 1, xl = m + s * w, xr = m - s * w;
            a1 += kl * (xl - a1); a2 += kl * (a1 - a2); b1 += kl * (xr - b1); b2 += kl * (b1 - b2);
            ha += kh * (a2 - ha); hb += kh * (b2 - hb); hr[size_t(i)] = (a2 - ha) * g; hi[size_t(i)] = (b2 - hb) * g;
        }
        fft(hr, hi);
    }

    static std::vector<std::pair<double, double>> pasos(const Ajustes& a, double seg) {
        std::vector<std::pair<double, double>> L; const double total = compasesDe(a) * 4;
        if (a.on(pAcelera)) {
            const double D[4] = {1, .5, .25, .125}, C[4] = {.5, .25, .125, .125}; double b = 0;
            for (int i = 0; i < 4; ++i) {
                const long n = std::max(1L, red(total * C[i] / D[i]));
                for (long k = 0; k < n && b < total - 1e-6; ++k) { L.emplace_back(b * seg, std::min(D[i], total - b) * seg); b += D[i]; }
            }
        } else {
            const double v = valorDiv(a.e(pDiv)), sw0 = a.f(pSwing) / 100 * v / 3; const long n = red(total / v);
            for (long k = 0; k < n; ++k) { const double sw = k % 2 ? sw0 : 0; L.emplace_back((double(k) * v + sw) * seg, (k % 2 ? v - sw : v + sw0) * seg); }
        }
        return L;
    }

    static std::vector<float> picos(const float* a, long len, int n) {
        std::vector<float> o(size_t(n), 0.f);
        for (int i = 0; i < n; ++i) { float m = 0; for (long k = long(double(i) * double(len) / n), z = long(double(i + 1) * double(len) / n); k < z; ++k) m = std::max(m, std::fabs(a[k])); o[size_t(i)] = m; }
        return o;
    }

public:
    // idVoz cambia cada vez que cambia la grabación: sirve para no recalcular de más
    std::shared_ptr<Resultado> render(const std::vector<float>& x, double sr, const Pedido& P, unsigned idVoz) {
        Ajustes a = P.a;
        if (!a.on(pCortesOn)) a.v[pNivelCortes] = 0;
        if (!a.on(pRevOn)) a.v[pNivelRev] = a.v[pEnvio] = 0;
        if (!a.on(pMovOn)) a.v[pFiltro] = a.v[pTono] = a.v[pCrece] = 0;

        auto R = std::make_shared<Resultado>();
        const double seg = 60 / P.bpm, Ts = compasesDe(a) * 4 * seg;
        const long T = red(Ts * sr), E = std::max(0L, std::min(long(x.size()) - 2, red(P.entrada * sr)));
        const long fin = std::min(long(x.size()), std::max(E + 1, red(P.fin * sr))), Nf = fin - E;
        Azar r(uint32_t(a.e(pSemilla)) * 7919u + 3u);
        auto X = [&](long i) -> double { return i >= 0 && i < long(x.size()) ? x[size_t(i)] : 0.0; };

        // 1. Pedazos de voz
        std::vector<double> bor;
        const double paso = (a.on(pAcelera) ? .25 : valorDiv(a.e(pDiv))) * seg * sr;
        const int corte = a.e(pCorte);
        if (corte == cGrilla) for (long k = 0; double(E) + double(k) * paso < double(fin) - sr * .03; ++k) bor.push_back(double(E) + double(k) * paso);
        else if (corte == cAzar) { bor.push_back(double(E)); double p = double(E); while (bor.size() < 24) { p += sr * (.06 + r() * .26); if (p > double(fin) - sr * .05) break; bor.push_back(p); } }
        else { bor.push_back(double(E)); std::vector<double> c; for (double t : P.cortes) { const double q = double(red(t * sr)); if (q > double(E) + sr * .02 && q < double(fin) - sr * .02) c.push_back(q); } std::sort(c.begin(), c.end()); bor.insert(bor.end(), c.begin(), c.end()); }
        if (bor.empty()) bor.push_back(double(E));
        std::vector<std::pair<long, long>> ped;
        for (size_t i = 0; i < bor.size(); ++i) ped.emplace_back(red(bor[i]), i + 1 < bor.size() ? red(bor[i + 1]) : fin);
        const long np = long(ped.size());

        // 2. Cortes sobre la grilla
        std::vector<float> ch(size_t(T), 0.f);
        std::vector<std::pair<double, double>> L;
        for (const auto& q : pasos(a, seg)) if (q.first >= Ts * a.f(pDesde) / 100 - 1e-6) L.push_back(q);
        const double nivC = a.f(pNivelCortes) / 100;
        for (long k = 0; k < long(L.size()); ++k) {
            const double t0 = L[size_t(k)].first, dur = L[size_t(k)].second;
            const bool suena = r() * 100 < a.f(pDens); const long al = long(r() * double(np));
            if (!suena || nivC <= 0) continue;
            const double pos = t0 / Ts; const long q = long(L.size()) - 1 - k; const int ord = a.e(pOrden);
            const long i = ord == oPrimero ? 0 : ord == oAvanza ? k % np : ord == oVuelve ? q % np : al;
            const long pa = ped[size_t(i)].first, pb = ped[size_t(i)].second;
            const bool rev = pos < a.f(pReves) / 100 - 1e-9;
            const long n0 = red(t0 * sr), n = std::min(T - n0, red(dur * sr * a.f(pGate) / 100));
            if (n < 4) continue;
            const double g = (1 - a.f(pCrece) / 100 * (1 - pos)) * nivC, fa = double(red(sr * .002)), fr = double(std::max(1L, std::min(n >> 1, red(sr * .006))));
            const long lar = pb - pa, usa = std::min(lar, n), tope = rev ? usa : lar; double leo = 0; long hechos = 0;
            for (long m = 0; m < n; ++m) {
                const double gp = double(n0 + m) / double(T), ra = std::pow(2, a.f(pTono) * (1 - gp) / 12);
                if (leo >= double(tope - 2)) break;
                const double ix = rev ? double(pa + usa - 1) - leo : double(pa) + leo; const long i0 = long(std::floor(ix)); const double fx = ix - double(i0);
                const double v = X(i0) * (1 - fx) + X(i0 + 1) * fx, resta = (double(tope) - leo) / ra;
                ch[size_t(n0 + m)] += float(v * g * std::min({1., double(m) / fa, double(n - m) / fr, resta / fr}));
                leo += ra; hechos = m;
            }
            R->bloques.push_back({t0, double(hechos) / sr, int(i), rev});
        }

        // 3. Reverb inverso: se da vuelta la voz, se le pone cola y se vuelve a dar vuelta
        std::vector<float> oL(size_t(T), 0.f), oR(size_t(T), 0.f), cL(size_t(T), 0.f), cR(size_t(T), 0.f);
        const double nivR = a.f(pNivelRev) / 100, env = a.f(pEnvio) / 100;
        if (nivR > 0 || env > 0) {
            double sil1 = .35; for (double c : P.cortes) if (c > P.entrada + .06) { sil1 = c - P.entrada; break; }
            const int tm = a.e(pToma); const double toma = tm == tSilaba ? std::min(sil1 * sr, .6 * sr) : tm == tTiempo ? seg * sr : 4 * sr;
            const long S = std::max(64L, std::min(Nf, red(toma))), N = T + S; const bool conCh = env > 0 && !R->bloques.empty();
            size_t F = 1; while (F < size_t(conCh ? 2 * T + S : N)) F <<= 1;
            char buf[256];
            std::snprintf(buf, sizeof buf, "%lu|%ld|%ld|%ld|%d|%ld|%ld|%ld|%d", (unsigned long)F, T, S, red(sr), a.e(pCar), red(a.f(pCurva) * 100), red(a.f(pBrillo) * 100), red(a.f(pAncho) * 100), a.e(pSemilla));
            if (claveH != buf) { claveH = buf; claveY.clear(); cola(T, F, sr, a, Ts); }
            std::vector<double> re, im; const long fs = std::max(1L, std::min(S >> 1, red(sr * .03)));
            auto conv = [&](bool voz, std::vector<float>& l, std::vector<float>& d) {
                re.assign(F, 0); im.assign(F, 0);
                if (voz) for (long i = 0; i < S; ++i) re[size_t(S - 1 - i)] = X(E + i) * std::min(1., double(S - i) / double(fs));
                else for (long i = 0; i < T; ++i) re[size_t(S + T - 1 - i)] = ch[size_t(i)];
                fft(re, im);
                for (size_t i = 0; i < F; ++i) { const double p = re[i], q = im[i]; re[i] = p * hr[i] - q * hi[i]; im[i] = -(p * hi[i] + q * hr[i]); }
                fft(re, im); l.resize(size_t(T)); d.resize(size_t(T));
                for (long i = 0; i < T; ++i) { l[size_t(i)] = float(re[size_t(N - 1 - i)] / double(F)); d[size_t(i)] = float(-im[size_t(N - 1 - i)] / double(F)); }
            };
            auto rms = [](const std::vector<float>& l, const std::vector<float>& d, long p, long q) { double s = 0; for (long i = p; i < q; ++i) s += double(l[size_t(i)]) * l[size_t(i)] + double(d[size_t(i)]) * d[size_t(i)]; return std::sqrt(s / 2 / double(std::max(1L, q - p))); };
            double ev = 0; for (long i = 0; i < S; ++i) ev += X(E + i) * X(E + i);
            double voz = std::sqrt(ev / double(S)); if (voz <= 0) voz = 1e-6;
            const double fi = double(std::min(T, red(.02 * sr) + red(double(T) * .12))), fo = double(red(sr * .006));
            auto suma = [&](const std::vector<float>& l, const std::vector<float>& d, double g) { for (long i = 0; i < T; ++i) { const double f = std::min({1., double(i) / fi, double(T - i) / fo}) * g; oL[size_t(i)] += float(l[size_t(i)] * f); oR[size_t(i)] += float(d[size_t(i)] * f); } };
            if (nivR > 0) {
                std::snprintf(buf, sizeof buf, "%u|%ld", idVoz, E);
                if (claveY != buf) { claveY = buf; conv(true, yL, yR); }
                const long k = red(std::min(.12 * sr, double(T) / 4)); suma(yL, yR, voz / (rms(yL, yR, T - k, T) + 1e-9) * nivR * .95);
            }
            if (conCh) {
                std::vector<float> l, d; conv(false, l, d); double pk = 0; const long w = red(sr * .1);
                for (long i = 0; i + w < T; i += w) pk = std::max(pk, rms(l, d, i, i + w));
                suma(l, d, voz / (pk + 1e-9) * env * .9);
            }
        }

        // 4. Filtro que abre hasta la entrada
        for (long i = 0; i < T; ++i) cL[size_t(i)] = cR[size_t(i)] = float(ch[size_t(i)] * (1 - env * .6));
        if (a.f(pFiltro) > 0) for (auto* b : {&oL, &oR, &cL, &cR}) {
            double s1 = 0, s2 = 0, a1 = 0, a2 = 0, a3 = 0; const double top = std::min(18000., sr * .44), lo = top * std::pow(220 / top, a.f(pFiltro) / 100), k = 1.25;
            for (long i = 0; i < T; ++i) {
                if (!(i & 31)) { const double g = std::tan(PI2 / 2 * lo * std::pow(top / lo, std::pow(double(i) / double(T), 1.4)) / sr); a1 = 1 / (1 + g * (g + k)); a2 = g * a1; a3 = g * a2; }
                float& s = (*b)[size_t(i)];
                const double v3 = s - s2, v1 = a1 * s1 + a2 * v3, v2 = s2 + a2 * s1 + a3 * v3; s1 = 2 * v1 - s1; s2 = 2 * v2 - s2; s = float(v2);
            }
        }

        // 5. Mezcla
        const long N = T + Nf; R->l.resize(size_t(N)); R->d.resize(size_t(N));
        for (long i = 0; i < T; ++i) { R->l[size_t(i)] = oL[size_t(i)] + cL[size_t(i)]; R->d[size_t(i)] = oR[size_t(i)] + cR[size_t(i)]; }
        const double ff = double(std::max(1L, std::min(Nf >> 1, red(sr * .01))));
        for (long i = 0; i < Nf; ++i) R->l[size_t(T + i)] = R->d[size_t(T + i)] = float(X(E + i) * std::min({1., double(i + 1) / (sr * .001), double(Nf - i) / ff}));
        for (long i = 0; i < N; ++i) R->pico = std::max({R->pico, std::fabs(R->l[size_t(i)]), std::fabs(R->d[size_t(i)])});
        R->T = T; R->sr = sr; R->bpm = P.bpm; R->entrada = P.entrada; R->fin = P.fin;
        for (const auto& q : ped) R->ped.emplace_back(double(q.first) / sr, double(q.second) / sr);
        R->picRev = picos(oL.data(), T, 700); R->picCh = picos(cL.data(), T, 1400); R->picVoz = picos(R->l.data() + T, Nf, 1000);
        return R;
    }
};

// Cambio de frecuencia de muestreo (sinc con ventana)
inline std::vector<float> remuestrear(const std::vector<float>& x, double de, double a) {
    if (std::fabs(de - a) < .5 || x.empty()) return x;
    const double q = a / de, c = std::min(1., q) * .96; const int M = int(std::ceil(24 / std::min(1., q)));
    std::vector<float> y(size_t(std::floor(double(x.size()) * q)));
    for (size_t i = 0; i < y.size(); ++i) {
        const double p = double(i) / q; const long c0 = long(std::floor(p)); double s = 0, w = 0;
        for (long k = c0 - M + 1; k <= c0 + M; ++k) {
            const double d = p - double(k), v = .5 + .5 * std::cos(PI2 / 2 * d / M), h = (std::fabs(d) < 1e-9 ? c : std::sin(PI2 / 2 * c * d) / (PI2 / 2 * d)) * v;
            w += h; if (k >= 0 && k < long(x.size())) s += h * x[size_t(k)];
        }
        y[i] = float(s / w);
    }
    return y;
}

} // namespace af
