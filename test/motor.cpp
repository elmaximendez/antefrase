#include "../Motor.hpp"
#include <cstdio>
#include <fstream>
#include <chrono>
using namespace af;
int main(){
  std::ifstream f("/home/claude/af/voz48.f32",std::ios::binary);std::vector<char>b((std::istreambuf_iterator<char>(f)),{});std::vector<float>x(b.size()/4);memcpy(x.data(),b.data(),b.size());
  auto F=analizar(x,48000);for(auto&q:F){printf("frase %.5f %.5f sil",q.ini,q.fin);for(double s:q.sil)printf(" %.4f",s);puts("");}
  Motor m;const char*N[]={"succion","acelerado","tartamudo","espejo","fantasma","cinta","goteo","rulo"};
  for(int k=0;k<8;++k){Pedido P;P.a=ajustesDe(k,Ajustes());P.bpm=92;P.entrada=F[0].ini;P.fin=F[0].fin;P.cortes=F[0].sil;
   auto t=std::chrono::steady_clock::now();auto R=m.render(x,48000,P,1);double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t).count();
   std::ifstream g(std::string("/home/claude/af/ref_")+N[k]+".f32",std::ios::binary);std::vector<char>c((std::istreambuf_iterator<char>(g)),{});std::vector<float>y(c.size()/4);memcpy(y.data(),c.data(),c.size());
   double e=0,s=0,mx=0;size_t n=std::min(y.size(),R->l.size());for(size_t i=0;i<n;++i){double d=R->l[i]-y[i];e+=d*d;s+=y[i]*y[i];mx=std::max(mx,std::fabs(d));}
   printf("%-10s %4.0f ms  muestras %zu/%zu  diferencia %.1f dB  max %.2g\n",N[k],ms,R->l.size(),y.size(),10*log10((e+1e-30)/s),mx);}
  auto y=remuestrear(x,48000,44100);printf("resample %zu -> %zu\n",x.size(),y.size());
}
