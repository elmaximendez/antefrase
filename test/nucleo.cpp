// Simula un host: reproduce un "tema" con la frase en el compás 5, captura y después escucha la previa.
#include "../Nucleo.hpp"
#include <cstdio>
#include <fstream>
using namespace af;
static int malas=0;
#define OK(c,...) do{bool k=(c);if(!k)++malas;printf("%s ",k?"ok   ":"FALLA");printf(__VA_ARGS__);puts("");}while(0)
int main(){
  std::ifstream f("/home/claude/af/voz48.f32",std::ios::binary);std::vector<char>b((std::istreambuf_iterator<char>(f)),{});std::vector<float>x(b.size()/4);memcpy(x.data(),b.data(),b.size());
  const double sr=48000,bpm=92,spb=60/bpm*sr;const long clip=long(16*spb);// clip en el beat 16
  std::vector<float>tema(size_t(clip+long(x.size())+96000),0.f);for(size_t i=0;i<x.size();++i)tema[size_t(clip)+i]=x[i];
  Nucleo N;N.activar(sr);
  auto correr=[&](double deBeat,long muestras,bool anda,std::vector<float>*sal,bool mudo=false,int bl=512,double bp=92){std::vector<float>l(2048),r(2048),ol(2048),orr(2048);long p=long(deBeat*60/bp*sr);long p0=p;while(p-p0<muestras){int n=bl?bl:64+rand()%900;for(int i=0;i<n;++i)l[i]=r[i]=(!mudo&&anda&&p+i>=0&&p+i<(long)tema.size())?tema[p+i]:0;N.procesar(l.data(),r.data(),ol.data(),orr.data(),n,anda,true,double(anda?p:p0)/sr*bp/60,bp);if(sal)for(int i=0;i<n;++i)sal->push_back(ol[i]-l[i]);p+=n;}};
  auto esperar=[&]{for(int i=0;i<500&&(N.calculando()||N.captura==capLista);++i)std::this_thread::sleep_for(std::chrono::milliseconds(5));std::this_thread::sleep_for(std::chrono::milliseconds(20));};
  N.armar();correr(0,4096,false,nullptr);OK(N.captura==capArmada,"queda armada con el tema parado");
  correr(12,long(9*sr),true,nullptr);std::this_thread::sleep_for(std::chrono::milliseconds(300));esperar();
  auto g=N.grabacion();auto q=N.marcas();OK(g&&g->enTema,"capturo sola, %zu frases, %.2f s",g?g->frases.size():0,g?g->x.size()/g->sr:0);
  double be=g->beatIni+q.entrada*bpm/60,real=16+.34275*bpm/60;OK(std::fabs(be-real)<.02,"entrada en beat %.4f (real %.4f, dif %.2f ms)",be,real,(be-real)*60/bpm*1000);
  for(int bl:{512,0}){std::vector<float>s;correr(8,long(14*spb),true,&s,false,bl);auto R=N.resultado();
   long ini=-1,fin=-1;for(long i=0;i<(long)s.size();++i)if(std::fabs(s[i])>1e-4){if(ini<0)ini=i;fin=i;}
   double bi=8+ini/spb,bf=8+fin/spb;OK(std::fabs(bi-(be-4))<.05&&std::fabs(bf-be)<.05,"bloque %d: previa de beat %.3f a %.3f (esperado %.3f a %.3f)",bl,bi,bf,be-4,be);
   long off=long(std::lround((be-4-8)*spb));double e=0,ss=0;for(long i=2000;i<R->T;++i){double d=s[off+i]-R->l[i];e+=d*d;ss+=R->l[i]*R->l[i];}double m=1e9;int mj=0;for(int j=-64;j<=64;++j){double ee=0;for(long i=2000;i<R->T-100;++i){double d=s[off+i+j]-R->l[i];ee+=d*d;}if(ee<m){m=ee;mj=j;}}OK(10*log10(m/ss+1e-20)<-60&&abs(mj)<=48,"contenido igual al calculado: %.0f dB, corrimiento %d muestras",10*log10(m/ss+1e-20),mj);}
  {std::vector<float>s;correr(be-2,long(4*spb),true,&s);double mx=0;for(int i=1;i<400;++i)mx=std::max(mx,(double)std::fabs(s[i]-s[i-1]));OK(mx<.06,"arranque a mitad de la previa sin clic (salto %.3f)",mx);}
  {std::vector<float>s;correr(be-2,24000,true,&s);size_t k=s.size();correr(be-1,4800,false,&s);double mx=0;for(size_t i=k-2;i<k+600;++i)mx=std::max(mx,(double)std::fabs(s[i+1]-s[i]));double q2=0;for(size_t i=k+1000;i<s.size();++i)q2=std::max(q2,(double)std::fabs(s[i]));OK(q2==0&&mx<.08,"al parar el tema se calla (salto %.3f)",mx);}
  // estado
  std::string e=N.guardar();Nucleo M;M.activar(sr);M.abrir(e.c_str());for(int i=0;i<pCantidad;++i)M.poner(i,N.par[i]);OK(std::fabs(M.bpm-92)<1e-3,"recuerda el tempo");for(int i=0;i<400&&M.calculando();++i)std::this_thread::sleep_for(std::chrono::milliseconds(5));
  {auto A=N.resultado(),B=M.resultado();double er=0,ss=0;if(A&&B&&A->l.size()==B->l.size())for(size_t i=0;i<A->l.size();++i){er+=std::pow(A->l[i]-B->l[i],2);ss+=std::pow(A->l[i],2);}OK(B&&A->l.size()==B->l.size()&&10*log10(er/ss)<-80,"guardar y abrir: %zu KB, diferencia %.0f dB",e.size()/1024,10*log10(er/ss));OK(M.marcas()==N.marcas()||std::fabs(M.marcas().entrada-N.marcas().entrada)<1e-5,"marcas iguales");}
  M.activar(44100);OK(M.resultado()->sr==44100&&!M.calculando(),"cambia a 44.1 kHz y espera el calculo");
  // tempo
  {std::vector<float>s;correr(8,1024,true,&s,true,512,120);esperar();OK(std::fabs(N.resultado()->T-2*sr)<2,"sigue el tempo: a 120 BPM la previa dura %.3f s",N.resultado()->T/sr);}
  // escucha
  N.tocar();{std::vector<float>s;correr(0,48000,false,&s);double mx=0;for(float v:s)mx=std::max(mx,(double)std::fabs(v));OK(mx>.05&&N.cabezal>0,"Escuchar suena con el tema parado (pico %.2f)",mx);}
  // cambios mientras suena
  {std::vector<float>s;for(int k=0;k<60;++k){N.poner(pNivelCortes,float(40+k));N.poner(pTono,float(k%12));correr(0,2048,false,&s);std::this_thread::sleep_for(std::chrono::milliseconds(6));}double mx=0;for(size_t i=1;i<s.size();++i)mx=std::max(mx,(double)std::fabs(s[i]-s[i-1]));OK(mx<.25&&std::isfinite(mx),"mover perillas mientras suena, sin clics (salto %.3f)",mx);}
  N.parar();
  // Pattern: la posicion vuelve atras antes de que haya voz
  N.armar();correr(0,24000,true,nullptr,true);correr(0,24000,true,nullptr,true);OK(N.aviso==avSalto,"avisa si la posicion vuelve atras");N.cancelar();std::this_thread::sleep_for(std::chrono::milliseconds(30));OK(N.captura==capNada,"cancelar");
  printf("%d fallas\n",malas);return malas;
}
