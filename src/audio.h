// Analisis de audio portable: bandas, golpes y compas. Entra mono float, salen niveles 0..1
#ifndef AUDIO_H
#define AUDIO_H
#include <math.h>
#include <string.h>
#define AN 2048
typedef struct{
  // salida (la lee el hilo de dibujo)
  volatile float bass,mid,treb,loud; // 0..1
  volatile int beats,bangs;          // contadores de eventos
  volatile float period;             // s entre pulsos si el compas es claro, si no 0
  // interno
  float sr,ring[AN],win[AN],re[AN],im[AN],tw[AN];int pos,fill,hop,init;
  float pk[3],avg[3],env[3],slow,fast,prevb,fluxm,since,quiet;float iv[8];int ni;double t;
}Ana;
static void ana_init(Ana*a,float sr){memset(a,0,sizeof *a);a->sr=sr;a->hop=(int)(sr/93.f);a->init=1;a->since=9;
  for(int i=0;i<AN;i++){a->win[i]=.5f-.5f*cosf(6.2831853f*i/AN);a->tw[i]=cosf(6.2831853f*i/AN);}
  for(int i=0;i<3;i++)a->pk[i]=.004f;}
static void ana_fft(Ana*a){float*r=a->re,*m=a->im;
  for(int i=1,j=0;i<AN;i++){int b=AN>>1;for(;j&b;b>>=1)j^=b;j^=b;if(i<j){float t=r[i];r[i]=r[j];r[j]=t;}}
  for(int n=2;n<=AN;n<<=1){int h=n/2,s=AN/n;for(int i=0;i<AN;i+=n)for(int k=0;k<h;k++){
    float c=a->tw[k*s],w=-a->tw[(k*s+AN*3/4)%AN];int p=i+k,q=p+h;
    float x=r[q]*c-m[q]*w,y=r[q]*w+m[q]*c;r[q]=r[p]-x;m[q]=m[p]-y;r[p]+=x;m[p]+=y;}}}
static float ana_band(Ana*a,float f0,float f1){int i0=(int)(f0*AN/a->sr),i1=(int)(f1*AN/a->sr);if(i0<1)i0=1;if(i1>AN/2-1)i1=AN/2-1;
  float s=0;for(int i=i0;i<=i1;i++)s+=a->re[i]*a->re[i]+a->im[i]*a->im[i];return sqrtf(s)*2.f/AN;}
static float a01(float x){return x<0?0:x>1?1:x;}
static void ana_hop(Ana*a){
  float dt=a->hop/a->sr;a->t+=dt;a->since+=dt;
  float e=0;for(int i=0;i<a->hop;i++){float v=a->ring[(a->pos-1-i+AN*2)%AN];e+=v*v;}e=sqrtf(e/a->hop);
  for(int i=0;i<AN;i++){a->re[i]=a->ring[(a->pos+i)%AN]*a->win[i];a->im[i]=0;}
  ana_fft(a);
  float b[3]={ana_band(a,35,110),ana_band(a,250,3200),ana_band(a,5000,14000)};
  // golpe fuerte tras silencio (antes de actualizar la media)
  a->quiet=a->slow<.012f?a->quiet+dt:0;
  if(e>.10f&&a->quiet>1.2f){a->bangs++;a->quiet=0;}
  a->slow+=(e-a->slow)*(1-expf(-dt/(e>a->slow?.25f:.7f)));
  float gate=a01((a->slow+e*.5f-.0012f)/.004f);
  static const float fl[3]={.004f,.004f,.0008f};float out[3];
  for(int q=0;q<3;q++){int i=q==0?1:q==1?0:2;
    if(b[i]>a->pk[i])a->pk[i]+=(b[i]-a->pk[i])*.35f;else a->pk[i]*=expf(-dt/9.f);   // ganancia automatica
    if(a->pk[i]<fl[i])a->pk[i]=fl[i];
    if(i==0&&a->pk[0]<a->pk[1]*.9f)a->pk[0]=a->pk[1]*.9f;   // el grave de una voz no cuenta como bombo
    a->avg[i]+=(b[i]-a->avg[i])*(1-expf(-dt/.9f));
    float v=(b[i]-a->avg[i]*(i==0?.60f:.30f))/(a->pk[i]*(i==0?.62f:.75f));v=a01(v)*gate;   // solo lo que sobresale
    a->env[i]+=(v-a->env[i])*(1-expf(-dt/(v>a->env[i]?.012f:i==0?.13f:.11f)));out[i]=a->env[i];
  }
  a->bass=out[0];a->mid=out[1];a->treb=out[2];a->loud=gate;
  // pulsos de grave y compas
  float fx=(b[0]-a->prevb)/a->pk[0];a->prevb=b[0];if(fx<0)fx=0;
  if(fx>.10f&&fx>a->fluxm*2.2f&&a->since>.26f&&gate>.5f){
    if(a->since<1.6f)a->iv[a->ni++&7]=a->since;else a->ni=0;
    a->since=0;a->beats++;
    float p=0;int n=a->ni<8?a->ni:8;
    if(n>=5){float s[8];for(int i=0;i<n;i++)s[i]=a->iv[i];for(int i=0;i<n;i++)for(int j=i+1;j<n;j++)if(s[j]<s[i]){float t=s[i];s[i]=s[j];s[j]=t;}
      float m=s[n/2];int ok=0;float sum=0;for(int i=0;i<n;i++)if(fabsf(s[i]-m)<m*.07f){ok++;sum+=s[i];}if(ok*4>=n*3)p=sum/ok;}
    a->period=p;
  }
  a->fluxm+=(fx-a->fluxm)*(1-expf(-dt/.35f));
  if(a->since>2.5f){a->period=0;a->ni=0;}
}
static void ana_feed(Ana*a,float v){unsigned u;memcpy(&u,&v,4);if((u&0x7f800000u)>=0x42000000u)v=0; // muestra invalida o absurda
  a->ring[a->pos]=v;a->pos=(a->pos+1)%AN;if(++a->fill>=a->hop){a->fill=0;ana_hop(a);}}
static void ana_zero(Ana*a){a->bass=a->mid=a->treb=a->loud=0;a->period=0;}
#endif
