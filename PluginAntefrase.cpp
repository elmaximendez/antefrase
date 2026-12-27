#include "PluginAntefrase.hpp"

START_NAMESPACE_DISTRHO

PluginAntefrase::PluginAntefrase() : Plugin(af::pCantidad, 0, 1) { n.srHost = getSampleRate(); }

void PluginAntefrase::initParameter(uint32_t i, Parameter& p) {
    const af::DefParam& d = af::def(int(i));
    p.hints = kParameterIsAutomatable;
    p.name = d.nombre; p.symbol = d.simbolo; p.unit = d.unidad;
    p.ranges.min = d.min; p.ranges.max = d.max; p.ranges.def = af::ajustesDe(1, af::Ajustes()).v[i];
    if (d.opciones || int(i) == af::pSemilla) p.hints |= kParameterIsInteger;
    if (d.opciones && d.max == 1) p.hints |= kParameterIsBoolean;
    if (d.opciones) {
        const uint8_t c = uint8_t(d.max + 1); auto* const v = new ParameterEnumerationValue[c]; const char* s = d.opciones;
        for (uint8_t k = 0; k < c; ++k) { const char* e = std::strchr(s, '|'); v[k].value = float(k); v[k].label = e ? String(std::string(s, e).c_str()) : String(s); s = e ? e + 1 : s; }
        p.enumValues.count = c; p.enumValues.restrictedMode = true; p.enumValues.values = v;
    }
}
void PluginAntefrase::initState(uint32_t, State& s) { s.key = "sesion"; s.label = "Sesion"; s.defaultValue = ""; s.hints = kStateIsOnlyForDSP; }
String PluginAntefrase::getState(const char* key) const { return std::strcmp(key, "sesion") == 0 ? String(const_cast<af::Nucleo&>(n).guardar().c_str()) : String(); }
void PluginAntefrase::setState(const char* key, const char* value) { if (std::strcmp(key, "sesion") == 0) n.abrir(value); }

void PluginAntefrase::run(const float** in, float** out, uint32_t frames) {
    if (!licencia->activa()) { // sin licencia el audio pasa intacto
        for (int c = 0; c < 2; ++c) if (out[c] != in[c]) std::memcpy(out[c], in[c], frames * sizeof(float));
        return;
    }
    const TimePosition& t = getTimePosition(); const double bpm = t.bbt.beatsPerMinute > 20 ? t.bbt.beatsPerMinute : 120;
    // barStartTick trae la posición cruda en negras (ver parche del framework); si falta, se deduce de las muestras
    const double beat = t.bbt.valid ? t.bbt.barStartTick : double(t.frame) / getSampleRate() * bpm / 60;
    n.procesar(in[0], in[1], out[0], out[1], long(frames), t.playing, true, beat, bpm);
}

Plugin* createPlugin() { return new PluginAntefrase(); }

END_NAMESPACE_DISTRHO
