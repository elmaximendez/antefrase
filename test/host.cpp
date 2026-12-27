// Host VST3 mínimo para probar Antefrase: carga el plugin, manda audio con tiempo de tema, abre la pantalla y guarda fotos.
#include <dlfcn.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iostream>
#include <map>
#include <mutex>
#include <poll.h>
#include <sstream>
#include <string>
#include <thread>
#include <unistd.h>
#include <vector>
#include "../../DPF/distrho/src/travesty/audio_processor.h"
#include "../../DPF/distrho/src/travesty/bstream.h"
#include "../../DPF/distrho/src/travesty/component.h"
#include "../../DPF/distrho/src/travesty/edit_controller.h"
#include "../../DPF/distrho/src/travesty/factory.h"
#include "../../DPF/distrho/src/travesty/host.h"
#include "../../DPF/distrho/src/travesty/message.h"
#include "../../DPF/distrho/src/travesty/view.h"
static uint32_t uno(void*) { return 1; }
struct Flujo : v3_bstream_cpp { Flujo* yo; std::vector<uint8_t> d; size_t p = 0;
  static Flujo* de(void* s) { return *static_cast<Flujo**>(s); }
  Flujo() { yo = this; query_interface = [](void* s, const v3_tuid i, void** o) -> v3_result { if (v3_tuid_match(i, v3_bstream_iid) || v3_tuid_match(i, v3_funknown_iid)) { *o = s; return V3_OK; } *o = nullptr; return V3_NO_INTERFACE; }; ref = unref = uno;
    stream.read = [](void* s, void* b, int32_t n, int32_t* r) -> v3_result { auto* f = de(s); const size_t k = std::min(size_t(n), f->d.size() - f->p); memcpy(b, f->d.data() + f->p, k); f->p += k; if (r) *r = int32_t(k); return V3_OK; };
    stream.write = [](void* s, void* b, int32_t n, int32_t* r) -> v3_result { auto* f = de(s); f->d.insert(f->d.end(), (uint8_t*)b, (uint8_t*)b + n); if (r) *r = n; return V3_OK; };
    stream.seek = [](void* s, int64_t p, int32_t m, int64_t* r) -> v3_result { auto* f = de(s); f->p = size_t(m == 0 ? p : m == 1 ? int64_t(f->p) + p : int64_t(f->d.size()) + p); if (r) *r = int64_t(f->p); return V3_OK; };
    stream.tell = [](void* s, int64_t* r) -> v3_result { *r = int64_t(de(s)->p); return V3_OK; }; } };
static std::map<uint32_t, double> cola; static std::mutex mc; static int ediciones = 0;
static std::vector<std::pair<v3_timer_handler**, uint64_t>> relojes; static std::vector<std::pair<v3_event_handler**, int>> eventos;
struct Manejador : v3_funknown { v3_component_handler h; Manejador() { query_interface = [](void* s, const v3_tuid i, void** o) -> v3_result { if (v3_tuid_match(i, v3_component_handler_iid) || v3_tuid_match(i, v3_funknown_iid)) { *o = s; return V3_OK; } *o = nullptr; return V3_NO_INTERFACE; }; ref = unref = uno; h.begin_edit = h.end_edit = [](void*, v3_param_id) -> v3_result { return V3_OK; }; h.perform_edit = [](void*, v3_param_id i, double v) -> v3_result { std::lock_guard<std::mutex> l(mc); cola[i] = v; ++ediciones; return V3_OK; }; h.restart_component = [](void*, int32_t) -> v3_result { return V3_OK; }; } } man; static Manejador* pman = &man;
struct Lazo : v3_run_loop_cpp { Lazo() { query_interface = [](void*, const v3_tuid, void** o) -> v3_result { *o = nullptr; return V3_NO_INTERFACE; }; ref = unref = uno; loop.register_event_handler = [](void*, v3_event_handler** h, int fd) -> v3_result { eventos.push_back({h, fd}); return V3_OK; }; loop.unregister_event_handler = [](void*, v3_event_handler** h) -> v3_result { for (size_t i = eventos.size(); i-- > 0;) if (eventos[i].first == h) eventos.erase(eventos.begin() + long(i)); return V3_OK; }; loop.register_timer = [](void*, v3_timer_handler** h, uint64_t ms) -> v3_result { relojes.push_back({h, ms}); return V3_OK; }; loop.unregister_timer = [](void*, v3_timer_handler** h) -> v3_result { for (size_t i = relojes.size(); i-- > 0;) if (relojes[i].first == h) relojes.erase(relojes.begin() + long(i)); return V3_OK; }; } } lazo; static Lazo* plazo = &lazo;
static Display* dpy; static Window win; static v3_plugin_view** vista;
struct Marco : v3_plugin_frame_cpp { Marco() { query_interface = [](void* s, const v3_tuid i, void** o) -> v3_result { if (v3_tuid_match(i, v3_run_loop_iid)) { *o = &plazo; return V3_OK; } if (v3_tuid_match(i, v3_plugin_frame_iid) || v3_tuid_match(i, v3_funknown_iid)) { *o = s; return V3_OK; } *o = nullptr; return V3_NO_INTERFACE; }; ref = unref = uno; frame.resize_view = [](void*, v3_plugin_view** v, v3_view_rect* r) -> v3_result { XResizeWindow(dpy, win, unsigned(r->right - r->left), unsigned(r->bottom - r->top)); v3_cpp_obj(v)->on_size(v, r); printf("tamaño %dx%d\n", r->right - r->left, r->bottom - r->top); return V3_OK; }; } } marco; static Marco* pmarco = &marco;
struct Lista : v3_attribute_list_cpp { Lista* yo; std::map<std::string, int64_t> n; std::map<std::string, double> f; std::map<std::string, std::vector<int16_t>> s; std::map<std::string, std::vector<uint8_t>> b; static Lista* de(void* p) { return *static_cast<Lista**>(p); }
  Lista() { yo = this; query_interface = [](void* p, const v3_tuid, void** o) -> v3_result { *o = p; return V3_OK; }; ref = unref = uno; attrlist.set_int = [](void* p, const char* k, int64_t v) -> v3_result { de(p)->n[k] = v; return V3_OK; }; attrlist.get_int = [](void* p, const char* k, int64_t* v) -> v3_result { auto* l = de(p); if (!l->n.count(k)) return V3_FALSE; *v = l->n[k]; return V3_OK; }; attrlist.set_float = [](void* p, const char* k, double v) -> v3_result { de(p)->f[k] = v; return V3_OK; }; attrlist.get_float = [](void* p, const char* k, double* v) -> v3_result { auto* l = de(p); if (!l->f.count(k)) return V3_FALSE; *v = l->f[k]; return V3_OK; };
    attrlist.set_string = [](void* p, const char* k, const int16_t* v) -> v3_result { std::vector<int16_t> q; while (*v) q.push_back(*v++); q.push_back(0); de(p)->s[k] = q; return V3_OK; }; attrlist.get_string = [](void* p, const char* k, int16_t* v, uint32_t t) -> v3_result { auto* l = de(p); if (!l->s.count(k)) return V3_FALSE; memcpy(v, l->s[k].data(), std::min(size_t(t), l->s[k].size() * 2)); return V3_OK; }; attrlist.set_binary = [](void* p, const char* k, const void* v, uint32_t t) -> v3_result { de(p)->b[k].assign((const uint8_t*)v, (const uint8_t*)v + t); return V3_OK; }; attrlist.get_binary = [](void* p, const char* k, const void** v, uint32_t* t) -> v3_result { auto* l = de(p); if (!l->b.count(k)) return V3_FALSE; *v = l->b[k].data(); *t = uint32_t(l->b[k].size()); return V3_OK; }; } };
struct Mens : v3_message_cpp { Mens* yo; std::string id; Lista l; static Mens* de(void* p) { return *static_cast<Mens**>(p); } Mens() { yo = this; query_interface = [](void* p, const v3_tuid, void** o) -> v3_result { *o = p; return V3_OK; }; ref = uno; unref = [](void* p) -> uint32_t { delete de(p); return 0; }; msg.get_message_id = [](void* p) -> const char* { return de(p)->id.c_str(); }; msg.set_message_id = [](void* p, const char* i) { de(p)->id = i ? i : ""; }; msg.get_attributes = [](void* p) -> v3_attribute_list** { return (v3_attribute_list**)&de(p)->l.yo; }; } };
struct App : v3_host_application_cpp { App() { query_interface = [](void* s, const v3_tuid i, void** o) -> v3_result { if (v3_tuid_match(i, v3_host_application_iid) || v3_tuid_match(i, v3_funknown_iid)) { *o = s; return V3_OK; } *o = nullptr; return V3_NO_INTERFACE; }; ref = unref = uno; app.get_name = [](void*, v3_str_128 n) -> v3_result { const char* k = "Host de prueba"; for (int i = 0; i < 15; ++i) n[i] = k[i]; return V3_OK; }; app.create_instance = [](void*, v3_tuid c, v3_tuid, void** o) -> v3_result { if (!v3_tuid_match(c, v3_message_iid)) return V3_NOT_IMPLEMENTED; auto* m = new Mens; *o = &m->yo; return V3_OK; }; } } app; static App* papp = &app;
// Cambios de parámetros
struct ColaP : v3_param_value_queue_cpp { uint32_t id; double v; ColaP* yo; static ColaP* de(void* s) { return *static_cast<ColaP**>(s); } void armar(uint32_t i, double x) { id = i; v = x; yo = this; query_interface = [](void*, const v3_tuid, void** o) -> v3_result { *o = nullptr; return V3_NO_INTERFACE; }; ref = unref = uno; queue.get_param_id = [](void* s) -> v3_param_id { return de(s)->id; }; queue.get_point_count = [](void*) -> int32_t { return 1; }; queue.get_point = [](void* s, int32_t, int32_t* o, double* x2) -> v3_result { *o = 0; *x2 = de(s)->v; return V3_OK; }; queue.add_point = [](void*, int32_t, double, int32_t*) -> v3_result { return V3_OK; }; } };
struct Cambios : v3_param_changes_cpp { Cambios* yo; std::vector<ColaP*> c; static Cambios* de(void* s) { return *static_cast<Cambios**>(s); } Cambios() { yo = this; query_interface = [](void*, const v3_tuid, void** o) -> v3_result { *o = nullptr; return V3_NO_INTERFACE; }; ref = unref = uno; changes.get_param_count = [](void* s) -> int32_t { return int32_t(de(s)->c.size()); }; changes.get_param_data = [](void* s, int32_t i) -> v3_param_value_queue** { return (v3_param_value_queue**)&de(s)->c[size_t(i)]->yo; }; changes.add_param_data = [](void*, const v3_param_id* i, int32_t* k) -> v3_param_value_queue** { static ColaP q; q.armar(*i, 0); static ColaP* p = &q; if (k) *k = 0; return (v3_param_value_queue**)&p; }; } };

static std::vector<float> tema; static std::atomic<bool> anda{false}, correr{true}; static std::atomic<double> beat{0}, bpm{92}; static std::atomic<int> saltos{0}; static std::vector<float> graba; static std::mutex mg; static std::atomic<bool> grabar{false}; static std::atomic<float> picoSal{0}; static double sr = 48000;
static v3_component** comp; static v3_audio_processor** proc; static v3_edit_controller** ctl;
static void bloque(int n) {
  static std::vector<float> a(4096), b(4096), c(4096), d(4096); const double bt = beat, t = bpm; const bool an = anda; const long p0 = long(std::llround(bt * 60 / t * sr));
  for (int i = 0; i < n; ++i) a[size_t(i)] = b[size_t(i)] = an && p0 + i >= 0 && p0 + i < long(tema.size()) ? tema[size_t(p0 + i)] : 0;
  float* in[2] = {a.data(), b.data()}; float* out[2] = {c.data(), d.data()}; v3_audio_bus_buffers bi{}, bo{}; bi.num_channels = bo.num_channels = 2; bi.channel_buffers_32 = in; bo.channel_buffers_32 = out;
  v3_process_context x{}; x.state = (an ? V3_PROCESS_CTX_PLAYING : 0) | V3_PROCESS_CTX_PROJECT_TIME_VALID | V3_PROCESS_CTX_TEMPO_VALID | V3_PROCESS_CTX_TIME_SIG_VALID; x.sample_rate = sr; x.project_time_in_samples = p0; x.project_time_quarters = bt; x.bpm = t; x.time_sig_numerator = 4; x.time_sig_denom = 4;
  Cambios cam; std::vector<ColaP> q; { std::lock_guard<std::mutex> l(mc); q.resize(cola.size()); size_t k = 0; for (auto& e : cola) { q[k].armar(e.first, e.second); cam.c.push_back(&q[k]); ++k; } cola.clear(); } Cambios* pc = &cam;
  v3_process_data pd{}; pd.symbolic_sample_size = V3_SAMPLE_32; pd.nframes = n; pd.num_input_buses = pd.num_output_buses = 1; pd.inputs = &bi; pd.outputs = &bo; pd.input_params = (v3_param_changes**)&pc; static Cambios sale; static Cambios* ps = &sale; pd.output_params = (v3_param_changes**)&ps; pd.ctx = &x;
  v3_cpp_obj(proc)->process(proc, &pd); float pk = 0; for (int i = 0; i < n; ++i) { if (!std::isfinite(c[size_t(i)])) ++saltos; pk = std::max(pk, std::fabs(c[size_t(i)])); } picoSal = std::max(pk, picoSal.load() * .9f);
  if (grabar) { std::lock_guard<std::mutex> l(mg); for (int i = 0; i < n; ++i) graba.push_back(c[size_t(i)] - a[size_t(i)]); }
  if (an) beat = bt + n * t / 60 / sr;
}
static void foto(const char* r) { XSync(dpy, False); XWindowAttributes w; XGetWindowAttributes(dpy, win, &w); XImage* m = XGetImage(dpy, win, 0, 0, unsigned(w.width), unsigned(w.height), AllPlanes, ZPixmap); if (!m) { puts("sin foto"); return; } std::ofstream f(r, std::ios::binary); f << "P6\n" << w.width << " " << w.height << "\n255\n"; for (int y = 0; y < w.height; ++y) for (int x = 0; x < w.width; ++x) { const unsigned long p = XGetPixel(m, x, y); const char q[3] = {char(p >> 16), char(p >> 8), char(p)}; f.write(q, 3); } XDestroyImage(m); }
int main(int, char** v) {
  setvbuf(stdout, nullptr, _IONBF, 0);
  { std::ifstream f("/home/claude/af/voz48.f32", std::ios::binary); std::vector<char> b((std::istreambuf_iterator<char>(f)), {}); std::vector<float> x(b.size() / 4); memcpy(x.data(), b.data(), b.size()); const long c = long(16 * 60 / 92. * sr); tema.assign(size_t(c) + x.size() + 96000, 0); for (size_t i = 0; i < x.size(); ++i) tema[size_t(c) + i] = x[i]; }
  void* h = dlopen(v[1], RTLD_NOW); if (!h) { puts(dlerror()); return 1; }
  auto ent = (bool (*)(void*))dlsym(h, "ModuleEntry"); auto sal = (bool (*)())dlsym(h, "ModuleExit"); auto fab = (v3_plugin_factory * *(*)()) dlsym(h, "GetPluginFactory"); printf("entrada %d\n", ent(h)); auto** f = fab();
  v3_class_info ci{}; v3_cpp_obj(f)->get_class_info(f, 0, &ci); printf("clases %d, \"%s\" (%s)\n", v3_cpp_obj(f)->num_classes(f), ci.name, ci.category); if (v3_cpp_obj(f)->create_instance(f, ci.class_id, v3_component_iid, (void**)&comp) != V3_OK) { puts("no crea"); return 1; }
  printf("iniciar %d\n", v3_cpp_obj_initialize(comp, (v3_funknown**)&papp)); printf("procesador %d, controlador %d\n", v3_cpp_obj_query_interface(comp, v3_audio_processor_iid, &proc), v3_cpp_obj_query_interface(comp, v3_edit_controller_iid, &ctl));
  v3_process_setup s{0, V3_SAMPLE_32, 1024, sr}; printf("setup %d, cola %u\n", v3_cpp_obj(proc)->setup_processing(proc, &s), v3_cpp_obj(proc)->get_tail_samples(proc)); v3_cpp_obj(comp)->activate_bus(comp, 0, 0, 0, 1); v3_cpp_obj(comp)->activate_bus(comp, 0, 1, 0, 1); v3_cpp_obj(comp)->set_active(comp, 1); v3_cpp_obj(proc)->set_processing(proc, 1);
  v3_cpp_obj(ctl)->set_component_handler(ctl, (v3_component_handler**)&pman); printf("parametros %d\n", v3_cpp_obj(ctl)->get_parameter_count(ctl));
  XInitThreads(); dpy = XOpenDisplay(nullptr); if (!dpy) { puts("sin pantalla"); return 1; }
  auto abrir = [&] { vista = v3_cpp_obj(ctl)->create_view(ctl, "editor"); v3_view_rect r{}; v3_cpp_obj(vista)->get_size(vista, &r); win = XCreateSimpleWindow(dpy, DefaultRootWindow(dpy), 0, 0, unsigned(r.right - r.left), unsigned(r.bottom - r.top), 0, 0, 0); XMapWindow(dpy, win); XSync(dpy, False); v3_cpp_obj(vista)->set_frame(vista, (v3_plugin_frame**)&pmarco); printf("pantalla %dx%d, adjuntar %d\n", r.right, r.bottom, v3_cpp_obj(vista)->attached(vista, (void*)uintptr_t(win), "X11EmbedWindowID")); };
  auto cerrar = [&] { v3_cpp_obj(vista)->removed(vista); v3_cpp_obj(vista)->set_frame(vista, nullptr); v3_cpp_obj_unref(vista); XDestroyWindow(dpy, win); XSync(dpy, False); };
  abrir(); std::thread au([] { while (correr) { bloque(480); usleep(10000); } });
  std::string lin; for (;;) {
    for (int k = 0; k < 2; ++k) { for (size_t i = 0; i < eventos.size(); ++i) { auto e = eventos[i]; v3_cpp_obj(e.first)->on_fd_is_set(e.first, e.second); } for (size_t i = 0; i < relojes.size(); ++i) { auto e = relojes[i].first; v3_cpp_obj(e)->on_timer(e); } }
    pollfd pf{0, POLLIN, 0}; if (poll(&pf, 1, 12) <= 0) continue; char c; if (read(0, &c, 1) != 1) break; if (c != '\n') { lin += c; while (read(0, &c, 1) == 1 && c != '\n') lin += c; }
    std::istringstream q(lin); lin.clear(); std::string o, a; q >> o >> a;
    if (o == "azar") { const int k = std::stoi(a); for (int i = 0; i < k; ++i) { const uint32_t id = uint32_t(rand() % 26); const double x = rand() / double(RAND_MAX); { std::lock_guard<std::mutex> l(mc); cola[id] = x; } v3_cpp_obj(ctl)->set_parameter_normalised(ctl, id, x); if (i % 7 == 0) bpm = 40 + rand() % 200; for (size_t j = 0; j < relojes.size(); ++j) { auto e = relojes[j].first; v3_cpp_obj(e)->on_timer(e); } usleep(9000); } bpm = 92; puts("azar listo"); } else if (o == "play") { beat = std::stod(a); anda = true; } else if (o == "stop") anda = false; else if (o == "bpm") bpm = std::stod(a); else if (o == "foto") { foto(a.c_str()); puts("foto"); }
    else if (o == "grabar") { std::lock_guard<std::mutex> l(mg); graba.clear(); grabar = true; } else if (o == "fin") { grabar = false; std::lock_guard<std::mutex> l(mg); std::ofstream w(a, std::ios::binary); w.write((char*)graba.data(), long(graba.size() * 4)); printf("grabado %zu\n", graba.size()); }
    else if (o == "guardar") { Flujo fl; Flujo* pf2 = &fl; const int r = v3_cpp_obj(comp)->get_state(comp, (v3_bstream**)&pf2); std::ofstream(a, std::ios::binary).write((char*)fl.d.data(), long(fl.d.size())); printf("guardar %d, %zu KB\n", r, fl.d.size() / 1024); }
    else if (o == "abrir") { std::ifstream w(a, std::ios::binary); Flujo fl; fl.d.assign((std::istreambuf_iterator<char>(w)), {}); Flujo* pf2 = &fl; const int r = v3_cpp_obj(comp)->set_state(comp, (v3_bstream**)&pf2); fl.p = 0; v3_cpp_obj(ctl)->set_component_state(ctl, (v3_bstream**)&pf2); printf("abrir %d\n", r); }
    else if (o == "param") { double x; q >> x; const uint32_t id = uint32_t(std::stoul(a)); { std::lock_guard<std::mutex> l(mc); cola[id] = x; } v3_cpp_obj(ctl)->set_parameter_normalised(ctl, id, x); } else if (o == "listar") { const int m = v3_cpp_obj(ctl)->get_parameter_count(ctl); for (int i = 0; i < m; ++i) { v3_param_info p{}; v3_cpp_obj(ctl)->get_parameter_info(ctl, i, &p); std::string t; for (int k = 0; k < 127 && p.title[k]; ++k) t += char(p.title[k]); const double z = v3_cpp_obj(ctl)->get_parameter_normalised(ctl, p.param_id); printf("%u:%s=%.3g ", p.param_id, t.c_str(), v3_cpp_obj(ctl)->normalised_parameter_to_plain(ctl, p.param_id, z)); } puts(""); }
    else if (o == "reabrir") { cerrar(); abrir(); } else if (o == "info") printf("beat %.2f pico %.3f ediciones %d malos %d\n", beat.load(), picoSal.load(), ediciones, saltos.load()); else if (o == "salir") break;
  }
  cerrar(); correr = false; au.join(); v3_cpp_obj(proc)->set_processing(proc, 0); v3_cpp_obj(comp)->set_active(comp, 0); v3_cpp_obj(ctl)->set_component_handler(ctl, nullptr); v3_cpp_obj_unref(ctl); v3_cpp_obj_unref(proc); v3_cpp_obj_terminate(comp); v3_cpp_obj_unref(comp); v3_cpp_obj_unref(f); sal(); puts("cerrado bien"); return 0;
}
