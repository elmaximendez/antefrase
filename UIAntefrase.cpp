#include "DistrhoUI.hpp"
#include "PluginAntefrase.hpp"
#include "Archivos.hpp"
#include "Recursos.hpp"
#include "extra/Sleep.hpp"

START_NAMESPACE_DISTRHO

using namespace af;
static constexpr float W = 1120, H = 784, SLIDER = 66;
static Color rgb(uint32_t h, float a = 1) { return Color(int(h >> 16 & 255), int(h >> 8 & 255), int(h & 255), a); }

struct Paleta { Color fondo1, fondo2, mod1, mod2, tecla1, tecla2, pozo, brillo, sombra, tinta, tenue, azul, coral, blanco; };
static Paleta paleta(bool claro) {
    if (claro) return {rgb(0xf4f5f8), rgb(0xd8dbe4), rgb(0xeef0f5), rgb(0xdfe2ea), rgb(0xfdfdfe), rgb(0xe6e8ef), rgb(0xcfd4df), rgb(0xffffff, .95f), rgb(0x6f7890, .42f), rgb(0x2a2d37), rgb(0x565a68), rgb(0x2b4bff), rgb(0xd9431f), rgb(0x2a2d37)};
    return {rgb(0x434653), rgb(0x23262f), rgb(0x343742), rgb(0x292c36), rgb(0x4a4e5c), rgb(0x353945), rgb(0x1a1c24), rgb(0xffffff, .15f), rgb(0x000000, .5f), rgb(0xeceef4), rgb(0xa9adbb), rgb(0x7f97ff), rgb(0xff8a66), rgb(0xeceef4)};
}

class UIAntefrase : public UI {
    enum Accion { zNada, zPreset, zValor, zPrende, zPerilla, zOir, zCapturar, zCargar, zDeshacer, zRehacer, zTema, zTamano, zEscuchar, zLoop, zFrase, zMover, zDetectar, zBorrar, zVariante, zArrastrar, zOnda, zEjemplo, zClave, zPegar, zActivar, zComprar };
    struct Zona { float x, y, w, h; Accion q; int a; float b; };
    struct Foto { Ajustes a; Marcas m; };

    Nucleo& n; const std::shared_ptr<lic::Gestor> licencia; Paleta C;
    std::string clave, avisoLic; bool avisoMal = false; unsigned licV = 0; double tLic = 0;
    FontId fMedio, fFuerte, fAncho;
    std::vector<Zona> zonas; Zona apr{0, 0, 0, 0, zNada, 0, 0}; int sobre = -1;
    float mx = -1, my = -1, ax = 0, ay = 0; double valArr = 0; uint32_t tUlt = 0; Zona zUlt{0, 0, 0, 0, zNada, 0, 0};
    bool movio = false; int sel = -1; double entArr = 0, tArr = 0; bool arrCorte = false;
    std::vector<Foto> hist, fut; Foto base; unsigned verV = 0, vozV = 0; double cabV = -2; int capV = -1, avV = 0; bool andaV = false, sonV = false;
    std::shared_ptr<const Grabacion> voz; std::shared_ptr<const Resultado> R; Marcas M;
    std::string msj; double tMsj = 0, t0 = 0; int tam = 0; float nivel = 0;
    std::string expRuta[2]; unsigned expV[2] = {0, 0};

public:
    UIAntefrase() : UI(DISTRHO_UI_DEFAULT_WIDTH, DISTRHO_UI_DEFAULT_HEIGHT), n(static_cast<PluginAntefrase*>(getPluginInstancePointer())->n), licencia(static_cast<PluginAntefrase*>(getPluginInstancePointer())->licencia), C(paleta(n.claro)) {
        fMedio = createFontFromMemory("medio", fuente_medio, sizeof fuente_medio, false);
        fFuerte = createFontFromMemory("fuerte", fuente_fuerte, sizeof fuente_fuerte, false);
        fAncho = createFontFromMemory("ancho", fuente_ancho, sizeof fuente_ancho, false);
        setGeometryConstraints(uint(W * .6f), uint(H * .6f), true);
        int w, h; areaDePantalla(w, h); double s = std::min({getScaleFactor(), (w - 40) / double(W), (h - 110) / double(H)}); s = std::max(.6, s);
        if (std::fabs(s - 1) > .01) setSize(uint(W * s), uint(H * s));
        leer(); base = foto(); vozV = n.vozV(); licV = licencia->terminadas();
    }

protected:
    void parameterChanged(uint32_t, float) override { repaint(); }
    void stateChanged(const char*, const char*) override { repaint(); }

    void uiIdle() override {
        t0 += 1. / 60; bool ya = mirarLicencia();
        if (n.vozV() != vozV) { vozV = n.vozV(); leer(); hist.clear(); fut.clear(); base = foto(); sel = -1; expV[0] = expV[1] = 0; setParameterValue(pCorte, n.par[pCorte]); ya = true; }
        if (n.version() != verV) { verV = n.version(); leer(); ya = true; }
        const int c = n.captura.load(); if (c != capV || c != capNada) { capV = c; ya = true; }
        const int a = n.aviso.load();
        if (a != avV) { avV = a; if (a == avSinVoz) decir("No se escuchó voz. Fijate que el plugin esté en el canal de la voz y probá de nuevo.", 9); if (a == avSalto) decir("La posición volvió atrás. Poné FL en modo Song y capturá de nuevo.", 9); if (a == avLargo) decir("La grabación es larga: uso los primeros 30 segundos.", 6); ya = true; }
        const double p = n.cabezal.load(); if (p != cabV) { cabV = p; ya = true; }
        if (n.sonando != sonV || n.hostAnda != andaV) { sonV = n.sonando; andaV = n.hostAnda; ya = true; }
        if (!msj.empty() && t0 > tMsj) { msj.clear(); ya = true; }
        nivel = std::max(nivel * .86f, n.nivelEntrada.load());
        if (ya) repaint();
    }

    void uiFileBrowserSelected(const char* f) override {
        if (!f) return;
        std::vector<float> x; double sr = 0; const std::string r(f); size_t k = r.find_last_of("/\\"); const std::string nom = k == std::string::npos ? r : r.substr(k + 1);
        if (!leerAudio(r, x, sr)) return decir("No pude leer ese archivo. Probá con WAV, AIFF, MP3 o FLAC.", 7);
        if (!n.cargar(std::move(x), sr, nom, false, 0, n.bpm)) return decir("No encontré voz en ese archivo: está en silencio o muy bajo.", 7);
        repaint();
    }

private:
    // ---- Estado ----
    void leer() { voz = n.grabacion(); R = n.resultado(); if (!arrCorte && apr.q != zOnda) M = n.marcas(); C = paleta(n.claro); }
    Foto foto() { return {n.ajustes(), M}; }
    static bool igual(const Foto& a, const Foto& b) { for (int i = 0; i < pCantidad; ++i) if (a.a.v[i] != b.a.v[i]) return false; return a.m == b.m; }
    void asentar() { const Foto f = foto(); if (igual(f, base)) return; hist.push_back(base); if (hist.size() > 80) hist.erase(hist.begin()); fut.clear(); base = f; repaint(); }
    void volver(std::vector<Foto>& de, std::vector<Foto>& a) { if (de.empty()) return; a.push_back(base); base = de.back(); de.pop_back(); aplicar(base.a); M = base.m; n.ponerMarcas(M); sel = -1; repaint(); }
    void valor(int p, float v) { v = std::max(def(p).min, std::min(def(p).max, v)); if (n.par[p] == v) return; n.poner(p, v); setParameterValue(uint32_t(p), v); repaint(); }
    void fijar(int p, float v) { editParameter(uint32_t(p), true); valor(p, v); editParameter(uint32_t(p), false); }
    void aplicar(const Ajustes& a) { for (int i = 0; i < pCantidad; ++i) if (n.par[i] != a.v[i]) fijar(i, a.v[i]); }
    void marcas() { n.ponerMarcas(M); repaint(); }
    void decir(const std::string& s, double seg = 5) { msj = s; tMsj = t0 + seg; repaint(); }
    int e(int p) const { return int(std::lround(n.par[p].load())); }
    std::vector<double> cortes() const { if (!voz) return {}; const int c = e(pCorte); return c == cSilabas || c == cMano ? Nucleo::cortesDe(*voz, M, c) : std::vector<double>(); }
    void aMano() { if (e(pCorte) == cMano) return; std::vector<double> q; if (e(pCorte) == cSilabas) q = cortes(); else if (R) for (size_t i = 1; i < R->ped.size(); ++i) q.push_back(R->ped[i].first); M.cortes = q; fijar(pCorte, cMano); }
    bool editado() const { const Ajustes r = ajustesDe(M.preset, n.ajustes()); for (int i = 0; i < pCantidad; ++i) if (i != pSemilla && i != pCompases && std::fabs(r.v[i] - n.par[i]) > .01f) return true; return false; }

    // ---- Dibujo: piezas ----
    void caja(float x, float y, float w, float h, float r, const Paint& p) { beginPath(); roundedRect(x, y, w, h, r); fillPaint(p); fill(); }
    void caja(float x, float y, float w, float h, float r, const Color& c) { beginPath(); roundedRect(x, y, w, h, r); fillColor(c); fill(); }
    void sombra(float x, float y, float w, float h, float r, float dy, float b, const Color& c) { Color z = c; z.alpha = 0; beginPath(); rect(x - b, y - b + dy, w + 2 * b, h + 2 * b); fillPaint(boxGradient(x, y + dy, w, h, r, b, c, z)); fill(); }
    void filo(float x, float y, float w, float h, float r) { Color z = C.brillo; z.alpha = 0; beginPath(); roundedRect(x + .6f, y + .6f, w - 1.2f, h - 1.2f, r); strokePaint(linearGradient(x, y, x, y + std::min(h, 22.f), C.brillo, z)); strokeWidth(1.2f); stroke(); }
    void tecla(float x, float y, float w, float h, float r, bool luz = false) { sombra(x, y, w, h, r, 2, 5, C.sombra); caja(x, y, w, h, r, linearGradient(x, y, x, y + h, C.tecla1, C.tecla2)); if (luz) caja(x, y, w, h, r, rgb(0xffffff, .06f)); filo(x, y, w, h, r); }
    void hundido(float x, float y, float w, float h, float r) { caja(x, y, w, h, r, C.pozo); Color z = C.sombra; z.alpha = 0; beginPath(); roundedRect(x, y, w, h, r); fillPaint(linearGradient(x, y, x, y + 8, C.sombra, z)); fill(); }
    float tx(float x, float y, const std::string& s, float t, FontId f, const Color& c, int al = ALIGN_LEFT) { if (s.empty()) return x; fontFaceId(f); fontSize(t); fillColor(c); textAlign(al | ALIGN_MIDDLE); return text(x, y + .5f, s.c_str(), nullptr); }
    void zona(float x, float y, float w, float h, Accion q, int a = 0, float b = 0) { zonas.push_back({x, y, w, h, q, a, b}); }
    bool encima(float x, float y, float w, float h) const { return mx >= x && mx < x + w && my >= y && my < y + h; }
    void apagar(bool si) { globalAlpha(si ? .38f : 1.f); }
    void boton(float x, float y, float w, float h, const std::string& s, Accion q, int a = 0, float b = 0, bool puede = true, float t = 14) { apagar(!puede); tecla(x, y, w, h, 10, puede && encima(x, y, w, h)); tx(x + w / 2, y + h / 2, s, t, fMedio, C.tinta, ALIGN_CENTER); apagar(false); if (puede) zona(x, y, w, h, q, a, b); }
    void led(float x, float y, bool on, const Color& c, float r = 4) { if (on) { Color z = c; z.alpha = 0; Color m = c; m.alpha = .55f; beginPath(); circle(x, y, r * 3); fillPaint(radialGradient(x, y, r * .6f, r * 3, m, z)); fill(); } beginPath(); circle(x, y, r); fillColor(on ? c : C.pozo); fill(); }
    void conLed(float x, float y, float w, float h, const std::string& s, bool on, const Color& c, Accion q, int a = 0) { tecla(x, y, w, h, 10, encima(x, y, w, h)); led(x + 16, y + h / 2, on, c); tx(x + 28, y + h / 2, s, 14, fMedio, C.tinta); zona(x, y, w, h, q, a); }
    void seg(float x, float y, float w, float h, const std::vector<const char*>& o, int v, Accion q, int p, bool puede = true, const std::vector<float>& prop = {}) {
        apagar(!puede); hundido(x, y, w, h, 11); float tot = 0; for (size_t i = 0; i < o.size(); ++i) tot += prop.empty() ? 1 : prop[i]; float px = x + 3;
        for (size_t i = 0; i < o.size(); ++i) { const float a = (w - 6) * (prop.empty() ? 1 : prop[i]) / tot; const bool s = int(i) == v; if (s) tecla(px, y + 3, a, h - 6, 8); else if (puede && encima(px, y, a, h)) caja(px, y + 3, a, h - 6, 8, rgb(0x888ea0, .14f)); tx(px + a / 2, y + h / 2, o[i], 13.5f, s ? fFuerte : fMedio, s ? C.tinta : C.tenue, ALIGN_CENTER); if (puede) zona(px, y, a, h, q, p, float(i)); px += a; }
        apagar(false);
    }
    static std::string num(int p, float v) { char b[32]; const long k = std::lround(v); std::snprintf(b, sizeof b, "%s%ld%s%s", p == pTono && k > 0 ? "+" : k < 0 ? "−" : "", std::labs(k), std::strcmp(def(p).unidad, "%") ? " " : "", def(p).unidad); return b; }
    void perilla(float cx, float cy, float r, int p, const Color& c, const char* nom, bool alLado = false) {
        const DefParam& d = def(p); const float v = (n.par[p] - d.min) / (d.max - d.min), a0 = 2.35619f, an = 4.71239f, g = a0 + an * v, c0 = p == pTono ? a0 + an / 2 : a0;
        beginPath(); arc(cx, cy, r + 3.5f, a0, a0 + an, CW); strokeColor(C.pozo); strokeWidth(3); lineCap(BUTT); stroke();
        if (std::fabs(g - c0) > .01f) { beginPath(); arc(cx, cy, r + 3.5f, std::min(g, c0), std::max(g, c0), CW); strokeColor(c); strokeWidth(3); stroke(); }
        sombra(cx - r + 2, cy - r + 2, 2 * r - 4, 2 * r - 4, r, 5, 9, C.sombra);
        beginPath(); circle(cx, cy, r); fillPaint(linearGradient(cx - r * .5f, cy - r, cx + r * .5f, cy + r, C.tecla1, C.tecla2)); fill(); filo(cx - r, cy - r, 2 * r, 2 * r, r);
        const float s = std::sin(g), k = std::cos(g); beginPath(); moveTo(cx + k * r * .38f, cy + s * r * .38f); lineTo(cx + k * r * .78f, cy + s * r * .78f); strokeColor(c); strokeWidth(3); lineCap(ROUND); stroke();
        if (alLado) { tx(cx + r + 16, cy - 9, num(p, n.par[p]), 14, fFuerte, C.tinta); tx(cx + r + 16, cy + 9, nom, 13, fMedio, C.tenue); zona(cx - r - 5, cy - r - 5, 2 * r + 10, 2 * r + 10, zPerilla, p); }
        else { tx(cx, cy + r + 16, num(p, n.par[p]), 14, fFuerte, C.tinta, ALIGN_CENTER); tx(cx, cy + r + 33, nom, 13, fMedio, C.tenue, ALIGN_CENTER); zona(cx - r - 6, cy - r - 6, 2 * r + 12, 2 * r + 12, zPerilla, p); }
    }
    void glifo(int k, float x, float y, float w, float h, const Color& c) {
        fillColor(c); auto b = [&](float a, float z, float an, float al) { beginPath(); roundedRect(x + a / 100 * w, y + z / 34 * h, an / 100 * w, al / 34 * h, 1); fill(); };
        auto tri = [&](float a, float z, float m) { beginPath(); moveTo(x + a / 100 * w, y + h / 2); lineTo(x + z / 100 * w, y + h / 2 - m * h); lineTo(x + z / 100 * w, y + h / 2 + m * h); closePath(); fill(); };
        auto cunha = [&](float m, const Color& q) { fillColor(q); beginPath(); moveTo(x, y + h / 2); bezierTo(x + w * .55f, y + h * .48f, x + w * .82f, y + h * (.5f - m * .6f), x + w, y + h * (.5f - m)); lineTo(x + w, y + h * (.5f + m)); bezierTo(x + w * .82f, y + h * (.5f + m * .6f), x + w * .55f, y + h * .52f, x, y + h / 2); fill(); fillColor(c); };
        if (k == 0) cunha(.5f, c);
        if (k == 1) { const float g[10][3] = {{0, 22, 14}, {25, 22, 18}, {50, 11, 22}, {62.5f, 11, 25}, {75, 5, 28}, {81.5f, 5, 30}, {88, 2, 32}, {91, 2, 33}, {94, 2, 34}, {97, 2, 34}}; for (auto& q : g) b(q[0], 17 - q[2] / 2, q[1], q[2]); }
        if (k == 2) for (int i = 0; i < 8; ++i) b(50 + float(i) * 6.25f, 2, 4, 30);
        if (k == 3) for (int i = 0; i < 8; ++i) { const float a = float(i) * 12.6f; if (i < 5) tri(a, a + 10, .36f); else tri(a + 10, a, .42f); }
        if (k == 4) { Color q = c; q.alpha *= .4f; cunha(.46f, q); const float g[6] = {6, 26, 40, 62, 78, 90}; for (int i = 0; i < 6; ++i) b(g[i], 11 - float(i), 7, 12 + float(i) * 2); }
        if (k == 5) for (int i = 0; i < 8; ++i) b(float(i) * 12.6f, 27 - float(i) * 3.6f, 10, 6);
        if (k == 6) { const float g[6][3] = {{6, 6, 9}, {30, 6, 14}, {38, 6, 12}, {62, 6, 22}, {80, 6, 19}, {94, 6, 30}}; for (auto& q : g) b(q[0], 17 - q[2] / 2, q[1], q[2]); }
        if (k == 7) for (int i = 0; i < 12; ++i) b(25 + float(i) * 6.3f, 1 + float(i) * 2.4f, 4, 6);
    }

    // ---- Pantalla ----
    static constexpr float SX = 14, SY = 64, SW = 1092, SH = 262, SB = 172; // SB: dónde empieza la grabación
    struct Med { double T, F, tot; float xe; };
    Med med() const { Med m; m.T = R->largoPrevia(); m.F = R->largoFrase(); m.tot = m.T + std::min(std::max(m.F + .12, m.T * .5), std::max(m.T * 1.25, 3.3)); m.xe = float(m.T / m.tot * SW); return m; }
    static float alto(double v) { return float(std::pow(std::min(1., v), .72)); }
    void onda(const std::vector<float>& a, float cy, const Color* c, const Paint* p) { if (a.size() < 2) return; const float x0 = a[0]; beginPath(); const size_t k = a.size() - 1; moveTo(x0, cy - a[1]); for (size_t i = 1; i < k; ++i) lineTo(x0 + float(i), cy - a[i + 1]); for (size_t i = k; i-- > 0;) lineTo(x0 + float(i), cy + a[i + 1]); closePath(); if (p) fillPaint(*p); else fillColor(*c); fill(); }
    static double maxDe(const std::vector<float>& v, double a, double b) { long i = std::max(0L, long(a)), z = std::min(long(v.size()), std::max(i + 1, long(b))); float m = 0; for (; i < z; ++i) m = std::max(m, v[size_t(i)]); return m; }

    void pantalla() {
        caja(SX, SY, SW, SH + 40, 18, rgb(0x0b0d14)); save(); scissor(SX, SY, SW, SH);
        translate(SX, SY);
        const Color gris = rgb(0x8d93a6), texto = rgb(0xb4b9c9);
        const int cap = n.captura; const bool hay = R && voz;
        if (hay) {
            const Med m = med(); const float xe = m.xe, top = 50, bot = SB - 8, cy = (top + bot) / 2, A = (bot - top) / 2; auto X = [&](double t) { return float(t / m.tot * SW); };
            const int oir = n.oir; const float on = oir == 2 ? .3f : 1.f, of = oir == 1 ? .3f : 1.f;
            beginPath(); rect(0, 0, xe, SB); fillPaint(linearGradient(0, 0, xe, 0, rgb(0x405cff, 0), rgb(0x405cff, .3f))); fill();
            const double sg = 60 / R->bpm; const int nb = int(std::lround(m.T / sg));
            for (int q = 0; q < nb; ++q) { const float a = X(q * sg); if (q) { beginPath(); rect(a, 0, 1, SH); fillColor(rgb(0xffffff, .13f)); fill(); } tx(a + (q ? 7 : 16), 15, std::to_string(nb - q), 13, fMedio, gris); }
            beginPath(); rect(0, SB, SW, 1); fillColor(rgb(0xffffff, .13f)); fill();
            // Reverb inverso con halo
            globalAlpha(on);
            for (int k = 3; k >= 0; --k) { std::vector<float> a{0}; for (int px = 0; px <= int(xe); ++px) a.push_back(std::min(A + 6, alto(maxDe(R->picRev, px / xe * 700, (px + 1) / xe * 700) * 1.5) * A * (k ? 1.f : 1.f) + (k ? float(k) * 4.f * std::min(1.f, 5 * alto(maxDe(R->picRev, px / xe * 700, (px + 1) / xe * 700))) : 0))); const float al = k ? .10f : 1.f; const Paint p = k ? linearGradient(0, 0, xe, 0, rgb(0x3a55ff, al), rgb(0x7f8cff, al)) : linearGradient(xe * .1f, 0, xe, 0, rgb(0x3450f5), rgb(0xb9a6ff)); onda(a, cy, nullptr, &p); }
            // Cortes
            const Color co = rgb(0xff8a66);
            for (const Bloque& b : R->bloques) {
                const float a = X(b.t), z = std::max(2.f, X(b.d) - 1.5f); caja(a, top, z, bot - top, std::min(4.f, z / 2), rgb(0xff8a66, .17f));
                std::vector<float> w{a}; for (int px = 0; px <= int(z); ++px) w.push_back(std::max(.4f, alto(maxDe(R->picCh, (a + float(px)) / xe * 1400, (a + float(px) + 1) / xe * 1400) * 1.5) * A)); onda(w, cy, &co, nullptr);
                if (z > 15) tx(a + 5, top + 10, (b.rev && z > 28 ? "‹ " : "") + std::to_string(b.i + 1), 13, fMedio, rgb(0xffc3ae));
            }
            // Frase
            globalAlpha(of); { std::vector<float> w{xe}; for (int px = 0; xe + float(px) < SW; ++px) { const double t = (xe + float(px)) / SW * m.tot - m.T; if (t > m.F) break; w.push_back(std::max(.5f, alto(maxDe(R->picVoz, t / m.F * 1000, (t + m.tot / SW) / m.F * 1000) * 1.5) * A)); } const Color bl = rgb(0xe8eaf2); onda(w, cy, &bl, nullptr); } globalAlpha(1);
            // Grabación alineada con la entrada
            const double E = M.entrada; auto Y = [&](double t) { return X(m.T + t - E); }; const float mb = (SB + SH) / 2 + 5, B = (SH - SB) / 2 - 11, xf = std::min(SW, Y(M.fin));
            std::vector<double> bo{E}; const auto cs = cortes(); const int cp = e(pCorte); if (cp == cSilabas || cp == cMano) bo.insert(bo.end(), cs.begin(), cs.end()); else { bo.clear(); for (auto& q : R->ped) bo.push_back(q.first); } std::sort(bo.begin(), bo.end());
            for (size_t i = 0; i < bo.size(); ++i) { const float a = Y(bo[i]), z = std::min(SW, Y(i + 1 < bo.size() ? bo[i + 1] : M.fin)); if (z <= a) continue; if (i % 2 == 0) { beginPath(); rect(a, SB + 1, z - a, SH - SB); fillColor(rgb(0xffffff, .06f)); fill(); } if (z - a > 13 && i < 40) tx(a + 6, SB + 12, std::to_string(i + 1), 13, fMedio, gris); }
            { const auto& x = voz->x; const double sr = voz->sr; std::vector<float> w[3]; int quien = -1; std::vector<std::pair<int, std::vector<float>>> tr; const double d = m.tot / SW;
              for (int px = 0; px < int(SW); ++px) { const double t = E - m.T + px * d; const long i0 = long(std::floor(t * sr)), i1 = long(std::floor((t + d) * sr)); if (i1 < 0 || i0 >= long(x.size())) { quien = -1; continue; } const long st = std::max(1L, (i1 - i0) >> 6); float v = 0; for (long i = std::max(0L, i0); i < std::min(i1, long(x.size())); i += st) v = std::max(v, std::fabs(x[size_t(i)])); const int q = float(px) < xe || float(px) > xf; if (q != quien) { tr.push_back({q, {float(px)}}); quien = q; } tr.back().second.push_back(std::max(.5f, alto(v / voz->norma) * B)); }
              for (auto& q : tr) { const Color c = q.first ? rgb(0x444a5c) : rgb(0xb9bfd0); onda(q.second, mb, &c, nullptr); } }
            for (size_t i = 0; i < cs.size(); ++i) { const float p = Y(cs[i]); if (p > SW) continue; const bool s = cp == cMano && int(i) == sel; const Color c = s ? co : rgb(0x8ea2ff); beginPath(); rect(p - (s ? 1.5f : .75f), SB + 1, s ? 3.f : 1.5f, SH - SB); fillColor(c); fill(); beginPath(); circle(p, SH - 9, s ? 7.f : 5.f); fill(); }
            // Línea de entrada
            for (int k = 3; k > 0; --k) { beginPath(); rect(xe - float(k) * 2.5f, 0, float(k) * 5, SH); fillColor(rgb(0xffffff, .05f)); fill(); } beginPath(); rect(xe - 1, 0, 2, SH); fillColor(rgb(0xffffff)); fill();
            tx(16, 36, presets()[size_t(M.preset)].nombre + std::string(editado() ? ", editado" : ""), 17, fAncho, rgb(0xffffff)); tx(xe + 12, 36, "Entra la voz", 13, fMedio, texto);
            fontFaceId(fMedio); fontSize(13); fillColor(texto); textAlign(ALIGN_LEFT | ALIGN_TOP); textBox(16, SH - 38, std::max(90.f, std::min(270.f, xe - 30)), "Tu grabación. Arrastrala para correr la entrada, tocala para cortar.");
            const double p = n.cabezal; if (p >= 0 && X(p) <= SW) { beginPath(); rect(X(p) - .75f, 22, 1.5f, SH); fillColor(rgb(0xffffff, .85f)); fill(); }
        }
        resetTransform(); restore(); save(); escalar();
        if (hay && cap == capNada) zona(SX, SY + SB, SW, SH - SB, zOnda);
        if (cap != capNada || !hay) {
            if (hay) { caja(SX, SY, SW, SH, 18, rgb(0x0b0d14, .86f)); }
            const float cx = SX + SW / 2, cy = SY + SH / 2; const char *a = "Capturá una frase", *b = "Tocá Capturar y dale play en FL, en modo Song, un poco antes de que entre la voz. Corta sola.";
            if (cap == capArmada) { a = "Esperando el play"; b = "Dale play en FL, en modo Song, un poco antes de que entre la voz."; }
            if (cap == capGrabando || cap == capLista) { a = "Escuchando"; b = "Dejá pasar la frase entera. Corta sola cuando termina."; }
            tx(cx, cy - 34, a, 26, fAncho, rgb(0xffffff), ALIGN_CENTER); tx(cx, cy + 2, b, 15, fMedio, texto, ALIGN_CENTER);
            if (cap != capNada) { const float w = 320, v = std::min(1.f, std::pow(nivel, .5f)); caja(cx - w / 2, cy + 32, w, 8, 4, rgb(0xffffff, .12f)); if (v > .02f) caja(cx - w / 2, cy + 32, w * v, 8, 4, rgb(0xff8a66)); }
            else { const float w = 230; const bool s = encima(cx - w / 2, cy + 28, w, 38); caja(cx - w / 2, cy + 28, w, 38, 10, rgb(0xffffff, s ? .18f : .1f)); tx(cx, cy + 47, "Probar con una voz de ejemplo", 14, fMedio, rgb(0xe8eaf2), ALIGN_CENTER); zona(cx - w / 2, cy + 28, w, 38, zEjemplo); }
        }
        if (!msj.empty()) { fontFaceId(fMedio); fontSize(14.5f); DGL_NAMESPACE::Rectangle<float> b; const float w = textBounds(0, 0, msj.c_str(), nullptr, b) + 32, x = SX + (SW - w) / 2, y = SY + SH - 46; caja(x, y, w, 36, 10, rgb(0x2b3350)); tx(x + w / 2, y + 18, msj, 14.5f, fMedio, rgb(0xffffff), ALIGN_CENTER); }
        // Pie
        const float y = SY + SH, hb = 30, yb = y + 5; beginPath(); rect(SX, y, SW, 1); fillColor(rgb(0xffffff, .11f)); fill();
        auto bp = [&](float x, float w, const char* s, Accion q, int a, bool puede) { apagar(!puede); caja(x, yb, w, hb, 8, rgb(0xffffff, puede && encima(x, yb, w, hb) ? .15f : .085f)); tx(x + w / 2, yb + hb / 2, s, 13.5f, fMedio, rgb(0xe8eaf2), ALIGN_CENTER); apagar(false); if (puede) zona(x, yb, w, hb, q, a); };
        const bool ok = hay && cap == capNada; float x = SX + SW - 8;
        x -= 126; bp(x, 126, "Detectar entrada", zDetectar, 0, ok); x -= 64; bp(x, 58, "+5 ms", zMover, 5, ok); x -= 64; bp(x, 58, "−5 ms", zMover, -5, ok); x -= 108; bp(x, 102, "Borrar corte", zBorrar, 0, ok && sel >= 0);
        if (voz && voz->frases.size() > 1) { x -= 36; bp(x, 30, "›", zFrase, 1, ok && M.frase + 1 < int(voz->frases.size())); char b[48]; std::snprintf(b, sizeof b, "Frase %d de %d", M.frase + 1, int(voz->frases.size())); x -= 104; tx(x + 49, yb + 15, b, 13.5f, fMedio, texto, ALIGN_CENTER); x -= 36; bp(x, 30, "‹", zFrase, -1, ok && M.frase > 0); }
        if (voz) { std::string s = voz->nombre; if (s.size() > 46) s = s.substr(0, 43) + "…"; if (voz->enTema) { const double bt = voz->beatIni + M.entrada * voz->bpm / 60; char b[64]; std::snprintf(b, sizeof b, " · entra en el compás %d.%d", int(std::floor(bt / 4)) + 1, int(std::floor(std::fmod(bt, 4))) + 1); s += b; } else s += " · sin lugar en el tema: arrastrala a la Playlist"; tx(SX + 16, yb + 15, s, 13.5f, fMedio, texto); }
        else tx(SX + 16, yb + 15, "Sin grabación", 13.5f, fMedio, texto);
        restore(); save(); escalar();
    }
    void escalar() { resetTransform(); scale(float(getWidth()) / W, float(getWidth()) / W); }

    void onNanoDisplay() override {
        zonas.clear(); if (n.claro != (C.tinta.red < .5f)) C = paleta(n.claro);
        save(); escalar(); beginPath(); rect(0, 0, W, H + 40); fillPaint(linearGradient(0, 0, 0, H, C.fondo1, C.fondo2)); fill();
        if (!licencia->activa()) { pantallaLicencia(); restore(); return; }
        const int cap = n.captura; const bool hay = R && voz, puede = hay && cap == capNada;
        // Encabezado
        tx(22, 35, "Antefrase", 27, fAncho, C.tinta); tx(174, 39, "YXC", 13, fMedio, C.tenue);
        { const float x = 974, w = 132; const bool g = cap != capNada; sombra(x, 14, w, 40, 11, 2, 6, C.sombra); caja(x, 14, w, 40, 11, g ? linearGradient(x, 14, x, 54, rgb(0xff7a55), rgb(0xe04d26)) : linearGradient(x, 14, x, 54, rgb(0x5a74ff), rgb(0x1f3bff))); if (encima(x, 14, w, 40)) caja(x, 14, w, 40, 11, rgb(0xffffff, .1f)); beginPath(); if (g) roundedRect(x + 18, 29, 10, 10, 2); else circle(x + 23, 34, 5); fillColor(rgb(0xffffff)); fill(); tx(x + 38, 34, cap == capNada ? "Capturar" : "Parar", 15, fFuerte, rgb(0xffffff)); zona(x, 14, w, 40, zCapturar); }
        boton(838, 14, 126, 40, "Cargar archivo", zCargar, 0, 0, cap == capNada);
        { char b[16]; std::snprintf(b, sizeof b, "%d%%", int(std::lround(getWidth() / W * 100))); boton(772, 14, 56, 40, b, zTamano, 0, 0, true, 13.5f); }
        boton(722, 14, 40, 40, "", zTema); beginPath(); circle(742, 34, 7.5f); strokeColor(C.tinta); strokeWidth(1.6f); stroke(); beginPath(); arc(742, 34, 7.5f, -1.5708f, 1.5708f, CW); closePath(); fillColor(C.tinta); fill();
        for (int k = 0; k < 2; ++k) { const bool p = !(k ? fut : hist).empty(); const float x = k ? 672.f : 622.f, s = k ? 1.f : -1.f, cx = x + 20; boton(x, 14, 40, 40, "", k ? zRehacer : zDeshacer, 0, 0, p); apagar(!p); beginPath(); moveTo(cx - s * 7, 40); bezierTo(cx - s * 9, 28, cx + s * 2, 27, cx + s * 6, 31); strokeColor(C.tinta); strokeWidth(1.8f); lineCap(ROUND); stroke(); beginPath(); moveTo(cx + s * 8, 25.5f); lineTo(cx + s * 7.5f, 33.5f); lineTo(cx - s * .5f, 32); closePath(); fillColor(C.tinta); fill(); apagar(false); }

        pantalla();

        // Reproducción
        { const float y = 376, h = 42; float x = 14; boton(x, y, 108, h, n.sonando ? "Parar" : "Escuchar", zEscuchar, 0, 0, puede, 16); x += 117; seg(x, y, 178, h, {"Todo", "Previa", "Frase"}, n.oir, zOir, 0); x += 187; conLed(x, y, 78, h, "Loop", n.loop, C.azul, zLoop); x += 92;
          char b[32]; const double t = n.bpm; std::snprintf(b, sizeof b, std::fabs(t - std::lround(t)) < .05 ? "%.0f BPM" : "%.1f BPM", t); for (char* c = b; *c; ++c) if (*c == ',') *c = '.'; tx(x, y + h / 2, b, 15, fFuerte, C.tinta); x += 80;
          tx(x, y + h / 2, "Compases", 14, fMedio, C.tinta); x += 70; seg(x, y, 99, h, {"½", "1", "2"}, e(pCompases), zValor, pCompases); x += 112;
          tx(x, y + h / 2, "Salida", 14, fMedio, C.tinta); x += 48; { const float w = SLIDER, v = (n.par[pSalida] + 24) / 36; hundido(x, y + h / 2 - 3, w, 6, 3); caja(x, y + h / 2 - 3, std::max(6.f, w * v), 6, 3, C.azul); sombra(x + w * v - 8, y + h / 2 - 8, 16, 16, 8, 2, 5, C.sombra); beginPath(); circle(x + w * v, y + h / 2, 9); fillPaint(linearGradient(0, y + 12, 0, y + 30, C.tecla1, C.tecla2)); fill(); filo(x + w * v - 9, y + h / 2 - 9, 18, 18, 9); zona(x - 10, y, w + 20, h, zPerilla, pSalida); tx(x + w + 16, y + h / 2, num(pSalida, n.par[pSalida]), 14, fFuerte, C.tinta); }
          for (int k = 0; k < 2; ++k) { const float w = k ? 96.f : 144.f, px = k ? 1010.f : 858.f; apagar(!puede); tecla(px, y, w, h, 10, puede && encima(px, y, w, h)); for (int i = 0; i < 6; ++i) { beginPath(); circle(px + 14 + float(i % 2) * 5, y + h / 2 - 5 + float(i / 2) * 5, 1.4f); fillColor(C.tenue); fill(); } tx(px + 28, y + h / 2, k ? "+ frase" : "Arrastrar previa", 14, fMedio, C.tinta); apagar(false); if (puede) zona(px, y, w, h, zArrastrar, k); } }

        // Presets
        for (int i = 0; i < int(presets().size()); ++i) { const float w = 129.5f, x = 14 + float(i) * (w + 8), y = 430, h = 68; const bool s = i == M.preset; if (s) { caja(x, y, w, h, 13, rgb(0x0b0d14)); glifo(i, x + 11, y + 11, w - 22, 26, rgb(0x8ea2ff)); } else { tecla(x, y, w, h, 13, encima(x, y, w, h)); glifo(i, x + 11, y + 11, w - 22, 26, C.tenue); } tx(x + w / 2, y + 53, presets()[size_t(i)].nombre, 14, fFuerte, s ? rgb(0xffffff) : C.tenue, ALIGN_CENTER); zona(x, y, w, h, zPreset, i); }

        // Módulos
        const float y = 510, hm = 258; auto modulo = [&](float x, float w, const char* t, int on, const Color& c) { sombra(x, y, w, hm, 18, 5, 10, C.sombra); caja(x, y, w, hm, 18, linearGradient(0, y, 0, y + hm, C.mod1, C.mod2)); filo(x, y, w, hm, 18); tx(x + 16, y + 25, t, 17, fAncho, C.tinta); const bool q = n.par[on] > .5f; const float bx = x + w - 44; sombra(bx, y + 10, 30, 30, 15, 2, 5, C.sombra); beginPath(); circle(bx + 15, y + 25, 15); fillPaint(linearGradient(0, y + 10, 0, y + 40, C.tecla1, C.tecla2)); fill(); filo(bx, y + 10, 30, 30, 15); led(bx + 15, y + 25, q, c, 5); zona(bx - 4, y + 6, 38, 38, zPrende, on); return q; };
        { const float x = 14; const bool on = modulo(x, 470, "Cortes", pCortesOn, C.coral); const bool az = e(pCorte) == cAzar || e(pOrden) == oAzar || e(pDens) < 100; boton(x + 296, y + 10, 118, 30, "Otra variante", zVariante, 0, 0, az && on, 13.5f);
          tx(x + 17, y + 56, "Cortar por", 13, fMedio, C.tenue); tx(x + 243, y + 56, "Qué pedazo suena", 13, fMedio, C.tenue);
          seg(x + 14, y + 66, 218, 36, {"Sílabas", "Grilla", "A mano", "Azar"}, e(pCorte), zValor, pCorte, true, {1.1f, .9f, 1.1f, .85f}); seg(x + 240, y + 66, 216, 36, {"Primero", "Avanza", "Vuelve", "Azar"}, e(pOrden), zValor, pOrden, true, {1.12f, 1.05f, 1.f, .8f});
          seg(x + 14, y + 110, 330, 36, {"1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32"}, e(pDiv), zValor, pDiv, !e(pAcelera)); conLed(x + 352, y + 110, 104, 36, "Acelerar", e(pAcelera) == 1, C.coral, zPrende, pAcelera);
          const int P[6] = {pNivelCortes, pGate, pDesde, pReves, pDens, pSwing}; const char* N[6] = {"Nivel", "Largo", "Desde", "Al revés", "Densidad", "Swing"}; for (int i = 0; i < 6; ++i) perilla(x + 14 + 442.f / 6 * (float(i) + .5f), y + 187, 24, P[i], C.coral, N[i]); if (!on) velo(x, 470, y, hm); }
        { const float x = 494; const bool on = modulo(x, 394, "Reverb inverso", pRevOn, C.azul); tx(x + 17, y + 56, "Carácter", 13, fMedio, C.tenue); seg(x + 14, y + 66, 366, 36, {"Placa", "Sala", "Nube"}, e(pCar), zValor, pCar); tx(x + 17, y + 128, "Lo alimenta", 13, fMedio, C.tenue); seg(x + 94, y + 110, 286, 36, {"1ª sílaba", "Un tiempo", "Frase"}, e(pToma), zValor, pToma);
          const int P[5] = {pNivelRev, pCurva, pBrillo, pAncho, pEnvio}; const char* N[5] = {"Nivel", "Curva", "Brillo", "Ancho", "Cortes"}; for (int i = 0; i < 5; ++i) perilla(x + 14 + 366.f / 5 * (float(i) + .5f), y + 187, 24, P[i], C.azul, N[i]); if (!on) velo(x, 394, y, hm); }
        { const float x = 898; const bool on = modulo(x, 208, "Movimiento", pMovOn, C.blanco); perilla(x + 46, y + 84, 24, pFiltro, C.blanco, "Filtro que abre", true); perilla(x + 46, y + 149, 24, pTono, C.blanco, "Tono inicial", true); perilla(x + 46, y + 214, 24, pCrece, C.blanco, "Crecida", true); if (!on) velo(x, 208, y, hm); }
        restore();
    }
    // ---- Activación ----
    bool mirarLicencia() {
        bool ya = false;
        if (licencia->terminadas() != licV) {
            licV = licencia->terminadas(); ya = true; avisoMal = true;
            switch (licencia->ultimo()) {
            case lic::rOk: decir("Listo, Antefrase quedó activado en esta computadora.", 6); break;
            case lic::rNoSeGuardo: decir("Activado, pero no pude guardar la licencia: te la voy a pedir la próxima vez.", 10); break;
            case lic::rNoExiste: avisoLic = "Gumroad no encontró esa clave. Fijate que esté entera, con los guiones."; break;
            case lic::rDevuelta: avisoLic = "Esa compra se devolvió o está en disputa: la clave ya no vale."; break;
            case lic::rSinLugar: avisoLic = "La clave ya se usó en " + std::to_string(lic::MAX_COMPUTADORAS) + " computadoras. Escribinos y te liberamos una."; break;
            case lic::rSinConexion: avisoLic = "No pude conectarme. Revisá internet y probá de nuevo."; break;
            case lic::rErrorServidor: avisoLic = "Gumroad contestó algo raro. Probá de nuevo en un rato."; break;
            }
        }
        if (!licencia->activa() && t0 > tLic) { tLic = t0 + 1; licencia->releer(); ya = ya || licencia->activa(); }
        return ya;
    }
    void ponerClave(const std::string& s) { clave = lic::normalizar(s).substr(0, 64); avisoLic.clear(); repaint(); }
    void pegar() {
        std::string s = lic::leerPortapapeles();
#ifndef _WIN32
        size_t k = 0; if (const void* d = getClipboard(k)) s.assign(static_cast<const char*>(d), k);
#endif
        if (lic::normalizar(s).empty()) { avisoLic = "No hay ninguna clave copiada."; avisoMal = true; repaint(); } else ponerClave(s);
    }
    void activarLicencia() {
        if (licencia->activar(clave)) { avisoLic = "Consultando a Gumroad…"; avisoMal = false; }
        else if (!licencia->ocupado()) { avisoLic = "Pegá la clave que te llegó con la compra."; avisoMal = true; }
        repaint();
    }
    void pantallaLicencia() {
        const float w = 580, h = 318, x = (W - w) / 2, y = (H - h) / 2 - 20, m = x + 30; const bool libre = !licencia->ocupado();
        tx(22, 35, "Antefrase", 27, fAncho, C.tinta); tx(174, 39, "YXC", 13, fMedio, C.tenue);
        sombra(x, y, w, h, 18, 5, 14, C.sombra); caja(x, y, w, h, 18, linearGradient(0, y, 0, y + h, C.mod1, C.mod2)); filo(x, y, w, h, 18);
        tx(m, y + 42, "Activá Antefrase", 24, fAncho, C.tinta);
        fontFaceId(fMedio); fontSize(15); fillColor(C.tenue); textAlign(ALIGN_LEFT | ALIGN_TOP); textLineHeight(1.3f);
        textBox(m, y + 68, w - 60, "Pegá la clave que te llegó con la compra. Se activa una sola vez, con internet. Mientras tanto, el audio pasa sin cambios.");
        hundido(m, y + 126, w - 60 - 110, 44, 11); const bool vacia = clave.empty(); Color g = C.tenue; if (vacia) g.alpha = .55f;
        save(); intersectScissor(m, y + 126, w - 60 - 118, 44); tx(m + 14, y + 148, vacia ? "XXXXXXXX-XXXXXXXX-XXXXXXXX-XXXXXXXX" : clave, 14.5f, vacia ? fMedio : fFuerte, vacia ? g : C.tinta); restore();
        if (libre) zona(m, y + 126, w - 60 - 110, 44, zClave);
        boton(x + w - 30 - 100, y + 126, 100, 44, "Pegar", zPegar, 0, 0, libre, 15);
        tx(m, y + 194, avisoLic, 14, fMedio, avisoMal ? C.coral : C.tenue);
        { const float by = y + h - 74; apagar(!libre); sombra(m, by, 140, 44, 11, 2, 6, C.sombra); caja(m, by, 140, 44, 11, linearGradient(0, by, 0, by + 44, rgb(0x5a74ff), rgb(0x1f3bff))); if (libre && encima(m, by, 140, 44)) caja(m, by, 140, 44, 11, rgb(0xffffff, .1f)); tx(m + 70, by + 22, libre ? "Activar" : "Activando…", 15, fFuerte, rgb(0xffffff), ALIGN_CENTER); apagar(false); if (libre) zona(m, by, 140, 44, zActivar);
          boton(m + 152, by, 190, 44, "Comprar una clave", zComprar, 0, 0, true, 15); }
    }
    bool onCharacterInput(const CharacterInputEvent& ev) override {
        if (licencia->activa() || licencia->ocupado() || (ev.mod & (kModifierControl | kModifierAlt | kModifierSuper))) return false;
        const std::string s = lic::normalizar(ev.string); if (s.empty()) return false;
        ponerClave(clave + s); return true;
    }
    bool teclaLicencia(const KeyboardEvent& ev) {
        if (!ev.press || licencia->ocupado()) return false;
        if (ev.key == kKeyBackspace) { if (!clave.empty()) ponerClave(clave.substr(0, clave.size() - 1)); return true; }
        if (ev.key == kKeyDelete) { ponerClave(""); return true; }
        if (ev.key == kKeyEnter) { activarLicencia(); return true; }
        if ((ev.mod & kModifierControl) && (ev.key == 'v' || ev.key == 'V')) { pegar(); return true; }
        return false;
    }

    void velo(float x, float w, float y, float h) { Color c = C.mod2; c.alpha = .6f; caja(x + 2, y + 46, w - 4, h - 48, 16, c); }

    // ---- Mouse ----
    float esc() const { return float(getWidth()) / W; }
    int buscar() const { for (int i = int(zonas.size()); i-- > 0;) { const Zona& z = zonas[size_t(i)]; if (mx >= z.x && mx < z.x + z.w && my >= z.y && my < z.y + z.h) return i; } return -1; }
    double tiempoEn(float x) const { const Med m = med(); return M.entrada - m.T + (x - SX) / SW * m.tot; }

    bool onMouse(const MouseEvent& ev) override {
        mx = float(ev.pos.getX()) / esc(); my = float(ev.pos.getY()) / esc(); if (ev.button != 1) return false;
        if (ev.press) {
            const int i = buscar(); if (i < 0) return false; const Zona z = zonas[size_t(i)]; apr = z; ax = mx; ay = my; movio = false;
            const bool doble = zUlt.q == z.q && zUlt.a == z.a && ev.time - tUlt < 380; tUlt = ev.time; zUlt = z;
            if (z.q == zPerilla) { if (doble) { fijar(z.a, z.a == pSalida ? 0.f : ajustesDe(M.preset, n.ajustes()).v[z.a]); asentar(); apr.q = zNada; zUlt.q = zNada; return true; } valArr = n.par[z.a]; editParameter(uint32_t(z.a), true); if (z.a == pSalida) deslizar(); return true; }
            if (z.q == zOnda && R && voz) { const Med m = med(); const double t = tiempoEn(mx), px = m.tot / SW; const auto c = cortes(); int k = -1; double d = 9 * px; for (size_t j = 0; j < c.size(); ++j) if (std::fabs(c[j] - t) < d) { d = std::fabs(c[j] - t); k = int(j); } tArr = t; entArr = M.entrada; arrCorte = k >= 0; if (arrCorte) { aMano(); sel = k; } repaint(); return true; }
            if (z.q == zArrastrar) return true;
            if (!licencia->activa()) getWindow().focus(); // si no, el host se queda con el teclado
            hacer(z); repaint(); return true;
        }
        const Zona z = apr; apr.q = zNada;
        if (z.q == zPerilla) { editParameter(uint32_t(z.a), false); asentar(); }
        if (z.q == zArrastrar && !movio) { const std::string r = exportar(z.a); if (!r.empty()) { decir("Guardé el WAV en Documentos, carpeta Antefrase.", 5); mostrarEnCarpeta(r); } }
        if (z.q == zOnda && R) {
            if (arrCorte) { if (sel >= 0 && sel < int(M.cortes.size())) { const double v = M.cortes[size_t(sel)]; std::sort(M.cortes.begin(), M.cortes.end()); sel = int(std::find(M.cortes.begin(), M.cortes.end(), v) - M.cortes.begin()); } }
            else if (!movio && tArr > M.entrada + .025 && tArr < M.fin - .025) { aMano(); M.cortes.push_back(tArr); std::sort(M.cortes.begin(), M.cortes.end()); sel = int(std::find(M.cortes.begin(), M.cortes.end(), tArr) - M.cortes.begin()); }
            else sel = -1;
            arrCorte = false; marcas(); asentar();
        }
        repaint(); return z.q != zNada;
    }
    void deslizar() { valor(pSalida, float(std::lround(-24 + (mx - apr.x - 10) / SLIDER * 36))); }
    bool onMotion(const MotionEvent& ev) override {
        const float px = mx, py = my; mx = float(ev.pos.getX()) / esc(); my = float(ev.pos.getY()) / esc();
        if (apr.q == zPerilla) { if (apr.a == pSalida) { deslizar(); return true; } const DefParam& d = def(apr.a); valArr = std::max(double(d.min), std::min(double(d.max), valArr + ((py - my) + (mx - px)) * (d.max - d.min) / ((ev.mod & kModifierShift) ? 900 : 190))); valor(apr.a, float(std::lround(valArr))); return true; }
        if (apr.q == zArrastrar && !movio && std::hypot(mx - ax, my - ay) > 6) { movio = true; const int k = apr.a; apr.q = zNada; const std::string r = exportar(k); if (!r.empty()) arrastrarArchivo(r); mx = my = -1; repaint(); return true; }
        if (apr.q == zOnda && R) { const double q = med().tot / SW; if (arrCorte) { if (sel >= 0 && sel < int(M.cortes.size())) { M.cortes[size_t(sel)] = std::max(M.entrada + .025, std::min(M.fin - .025, tiempoEn(mx))); movio = true; marcas(); } } else if (movio || std::fabs(mx - ax) > 5) { movio = true; M.entrada = std::max(0., std::min(M.fin - .1, entArr - (mx - ax) * q)); marcas(); } return true; }
        const int s = buscar(); if (s != sobre) { sobre = s; repaint(); const Accion q = s >= 0 ? zonas[size_t(s)].q : zNada; setCursor(q == zPerilla ? (zonas[size_t(s)].a == pSalida ? kMouseCursorLeftRight : kMouseCursorUpDown) : q == zNada ? kMouseCursorArrow : q == zOnda ? kMouseCursorLeftRight : kMouseCursorHand); }
        return false;
    }
    bool onScroll(const ScrollEvent& ev) override {
        mx = float(ev.pos.getX()) / esc(); my = float(ev.pos.getY()) / esc(); const int i = buscar(); if (i < 0 || zonas[size_t(i)].q != zPerilla) return false;
        const int p = zonas[size_t(i)].a; const float d = ev.delta.getY() > 0 ? 1.f : -1.f; fijar(p, n.par[p] + d * ((ev.mod & kModifierShift) || p == pTono || p == pSalida ? 1.f : 3.f)); asentar(); return true;
    }
    bool onKeyboard(const KeyboardEvent& ev) override { if (!licencia->activa()) return teclaLicencia(ev); if (ev.press && (ev.key == kKeyDelete || ev.key == kKeyBackspace) && sel >= 0) { hacer({0, 0, 0, 0, zBorrar, 0, 0}); return true; } return false; }

    void hacer(const Zona& z) {
        switch (z.q) {
        case zPreset: { M.preset = z.a; Ajustes a = ajustesDe(z.a, n.ajustes()); if (e(pCorte) == cMano) a.v[pCorte] = float(cMano); aplicar(a); marcas(); asentar(); if (R && !n.sonando && !n.hostAnda && n.captura == capNada) n.tocar(); break; }
        case zValor: if (z.a == pCorte) { if (int(z.b) == cMano) aMano(); else fijar(pCorte, z.b); sel = -1; marcas(); } else fijar(z.a, z.b); asentar(); break;
        case zPrende: fijar(z.a, n.par[z.a] > .5f ? 0.f : 1.f); asentar(); break;
        case zOir: n.oir = int(z.b); break;
        case zCapturar: n.parar(); n.armar(); break;
        case zCargar: { n.parar(); FileBrowserOptions o; o.title = "Cargar una voz"; openFileBrowser(o); break; }
        case zDeshacer: volver(hist, fut); break;
        case zRehacer: volver(fut, hist); break;
        case zTema: n.claro = !n.claro; C = paleta(n.claro); break;
        case zTamano: { static const double T[5] = {.75, 1, 1.25, 1.5, 2}; int w, h; areaDePantalla(w, h); const double a = getWidth() / W; double s = T[0]; for (double t : T) if (t > a + .02) { s = t; break; } if (H * s > h - 60 || W * s > w) s = T[0]; setSize(uint(W * s), uint(H * s)); break; }
        case zEscuchar: if (n.sonando) n.parar(); else if (n.hostAnda) decir("FL está andando: pará el tema para escuchar desde acá.", 4); else n.tocar(); break;
        case zLoop: n.loop = !n.loop; break;
        case zFrase: if (voz) { M.frase = std::max(0, std::min(int(voz->frases.size()) - 1, M.frase + z.a)); const Frase& f = voz->frases[size_t(M.frase)]; M.entrada = f.ini; M.fin = f.fin; M.cortes.clear(); if (e(pCorte) == cMano) fijar(pCorte, cSilabas); sel = -1; marcas(); asentar(); } break;
        case zMover: M.entrada = std::max(0., std::min(M.fin - .1, M.entrada + z.a / 1000.)); marcas(); asentar(); break;
        case zDetectar: if (voz && M.frase < int(voz->frases.size())) { M.entrada = voz->frases[size_t(M.frase)].ini; M.fin = voz->frases[size_t(M.frase)].fin; marcas(); asentar(); } break;
        case zBorrar: if (sel >= 0 && sel < int(M.cortes.size())) { M.cortes.erase(M.cortes.begin() + sel); sel = -1; marcas(); asentar(); } break;
        case zVariante: fijar(pSemilla, e(pSemilla) >= 999 ? 1.f : float(e(pSemilla) + 1)); asentar(); break;
        case zEjemplo: { std::vector<float> x; double sr; if (leerMp3(voz_ejemplo, sizeof voz_ejemplo, x, sr)) n.cargar(std::move(x), sr, "Voz de ejemplo, sintética", false, 0, n.bpm); break; }
        case zPegar: pegar(); break;
        case zActivar: activarLicencia(); break;
        case zComprar: lic::abrirWeb(lic::URL_COMPRAR); break;
        default: break;
        }
    }

    // Cada versión distinta se guarda con un número nuevo: los WAV que ya están en la Playlist no se pisan
    std::string exportar(int conFrase) {
        for (int i = 0; i < 100 && n.calculando(); ++i) d_msleep(10);
        R = n.resultado(); if (!R) return {}; const unsigned v = n.version(); if (expV[conFrase] == v && existe(expRuta[conFrase])) return expRuta[conFrase];
        static const char* N[8] = {"Succion", "Acelerado", "Tartamudo", "Espejo", "Fantasma", "Cinta", "Goteo", "Rulo"};
        const std::string c = carpetaExportar(); if (c.empty()) { decir("No pude crear la carpeta Antefrase en Documentos.", 7); return {}; }
        char b[128]; std::string r; for (int k = 1; k < 10000; ++k) { std::snprintf(b, sizeof b, "Antefrase %s %ld BPM%s %03d.wav", N[M.preset], std::lround(R->bpm), conFrase ? " con frase" : "", k); r = c + b; if (!existe(r)) break; }
        std::vector<float> l(R->l.begin(), conFrase ? R->l.end() : R->l.begin() + R->T), d(R->d.begin(), conFrase ? R->d.end() : R->d.begin() + R->T); const float g = float(std::pow(10, n.par[pSalida] / 20)); float pk = 0;
        for (size_t i = 0; i < l.size(); ++i) { if (long(i) < R->T) { l[i] *= g; d[i] *= g; } pk = std::max({pk, std::fabs(l[i]), std::fabs(d[i])}); }
        if (!escribirWav(r, l.data(), d.data(), l.size(), R->sr, pk > .98f ? .98 / pk : 1)) { decir("No pude guardar el WAV en Documentos.", 7); return {}; }
        expRuta[conFrase] = r; expV[conFrase] = v; return r;
    }
    DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(UIAntefrase)
};

UI* createUI() { return new UIAntefrase(); }

END_NAMESPACE_DISTRHO
