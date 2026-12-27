#pragma once
#include "DistrhoPlugin.hpp"
#include "Nucleo.hpp"
#include "Licencia.hpp"

START_NAMESPACE_DISTRHO

class PluginAntefrase : public Plugin {
public:
    PluginAntefrase();
    af::Nucleo n;
    const std::shared_ptr<af::Licencia> lic = af::Licencia::compartida();
protected:
    const char* getLabel() const override { return "Antefrase"; }
    const char* getDescription() const override { return "Reverb inverso, stutters y chops para antes de que entre la voz."; }
    const char* getMaker() const override { return "YXC"; }
    const char* getHomePage() const override { return ""; }
    const char* getLicense() const override { return "Propietaria"; }
    uint32_t getVersion() const override { return d_version(0, 1, 0); }
    void initParameter(uint32_t i, Parameter& p) override;
    void initState(uint32_t i, State& s) override;
    float getParameterValue(uint32_t i) const override { return n.par[i].load(); }
    void setParameterValue(uint32_t i, float v) override { n.poner(int(i), v); }
    String getState(const char* key) const override;
    void setState(const char* key, const char* value) override;
    void activate() override { if (!lic->activa()) lic->leer(); n.activar(getSampleRate()); }
    void sampleRateChanged(double sr) override { n.activar(sr); }
    void run(const float** in, float** out, uint32_t frames) override;
private:
    DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PluginAntefrase)
};

END_NAMESPACE_DISTRHO
