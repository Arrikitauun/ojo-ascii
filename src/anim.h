// Movimiento: seguimiento, microsacadas, parpadeo aleatorio, pupila
#ifndef ANIM_H
#define ANIM_H
#include "ojo.h"
#include "audio.h"
typedef struct{
  float bmin,bmax;            // segundos entre parpadeos
  float next,ph;int st;       // st 0 abierto 1 cerrando 2 cerrado 3 abriendo
  float hold;int held,dbl;
  float sx,sy,snext,t;
  EyeState s;
  // emociones y sueno
  float sleepAfter;           // s sin raton hasta dormirse (0 = nunca)
  float idle,still,droop,spd,lx,ly,shock,rage,rx,ry,rnext;int seen,asleep,wakeblinks;
  // audio
  float again;                // intensidad (0 = apagado)
  const Ana*src[2];int sb[2],sg[2];float hear,sinceBeat,pb,pbase,jx,jy,jt;
}Anim;
#ifndef DROWSY
#define DROWSY 11.f          // s que tarda en caer dormido
#endif
static int badf(float f){uint32_t u;memcpy(&u,&f,4);return (u&0x7f800000u)==0x7f800000u;} // NaN/inf (isnan no sirve con -ffast-math)
static float next_blink(Anim*a){return a->bmin+(a->bmax-a->bmin)*rnd();}
static void anim_init(Anim*a){a->next=next_blink(a);a->s.pupil=a->pbase=.34f;}
static void anim_wake(Anim*a){
  if(a->asleep||a->droop>.45f){a->shock=1.15f;a->wakeblinks=2;a->next=.75f;a->rage=0;}
  a->asleep=0;a->idle=0;
}
static void anim_press(Anim*a){int slept=a->asleep||a->droop>.45f;anim_wake(a);if(slept)return;a->held=1;a->rage+=.30f;if(a->rage>1.9f)a->rage=1.9f;if(a->st==0||a->st==3){a->st=1;a->dbl=0;}}
static void anim_release(Anim*a){a->held=0;}
// tx,ty: cursor respecto al centro del ojo, en unidades del ojo
static void anim_step(Anim*a,float dt,float tx,float ty){
  if(!(dt>=.0005f))dt=.0005f;   // nunca cero: abajo se divide por dt
  float*bp[]={&a->spd,&a->droop,&a->pb,&a->pbase,&a->s.gx,&a->s.gy,&a->s.close,&a->s.pupil,&a->s.wide,&a->s.squint,&a->s.anger,&a->s.breath,&a->s.talk,&a->s.spark,&a->ph,&a->t,&a->rage,&a->shock,&a->idle,&a->still,&a->hear,&a->next};
  for(int i=0;i<(int)(sizeof bp/sizeof*bp);i++)if(badf(*bp[i]))*bp[i]=0;   // si algo se corrompe, se recupera solo
  a->t+=dt;
  if(!a->seen){a->seen=1;a->lx=tx;a->ly=ty;}
  float mv=sqrtf((tx-a->lx)*(tx-a->lx)+(ty-a->ly)*(ty-a->ly));a->lx=tx;a->ly=ty;
  a->spd+=(mv/dt-a->spd)*(1-expf(-dt*9.f));
  if(mv>.004f){
    if(a->still>4.f&&!a->asleep&&mv/dt>9.f&&a->droop<.3f)a->shock=.75f;       // tiron tras la calma: susto
    anim_wake(a);a->still=0;
  }else{a->still+=dt;if(!a->held)a->idle+=dt;}
  // audio: musica o voz lo mantienen despierto; un golpe tras silencio lo asusta
  float ab=0,am=0,ah=0,al=0,per=0;a->sinceBeat+=dt;
  for(int i=0;i<2;i++){const Ana*u=a->src[i];if(!u)continue;
    if(a->again>0){ab=fmaxf(ab,u->bass);am=fmaxf(am,u->mid);ah=fmaxf(ah,u->treb);al=fmaxf(al,u->loud);if(u->period>0)per=u->period;
      if(u->beats!=a->sb[i])a->sinceBeat=0;
      if(u->bangs!=a->sg[i]){if(a->asleep||a->droop>.45f)anim_wake(a);else{a->shock=.75f;a->idle=0;}}}
    a->sb[i]=u->beats;a->sg[i]=u->bangs;}
  a->hear=al>.5f?a->hear+dt:0;if(a->hear>1.5f&&!a->asleep)a->idle=0;
  if(a->asleep)ab=am=ah=0;
  float g=a->again;
  a->pb+=(ab*g-a->pb)*(1-expf(-dt*(ab*g>a->pb?38.f:11.f)));
  a->s.talk+=(am*g-a->s.talk)*(1-expf(-dt*(am*g>a->s.talk?16.f:7.f)));
  a->s.spark+=(ah*g-a->s.spark)*(1-expf(-dt*24.f));
  a->jt-=dt;if(a->jt<=0){a->jt=.055f;a->jx=(rnd()-.5f)*a->s.spark*.030f;a->jy=(rnd()-.5f)*a->s.spark*.018f;a->s.sph=rnd();}
  // sueno
  float dz=a->sleepAfter>0?clampf((a->idle-a->sleepAfter)/DROWSY,0,1):0,dt2;
  if(dz>=1)a->asleep=1;
  if(a->asleep)dt2=1;
  else if(dz>0){float nod=.5f+.5f*sinf(dz*dz*19.f-1.6f);dt2=clampf(.18f*smooth(0,.2f,dz)+.42f*dz+.50f*dz*nod,0,.97f);}  // cabezadas
  else dt2=0;
  a->droop+=(dt2-a->droop)*(1-expf(-dt*(dt2<a->droop?(a->idle<1?20.f:5.f):2.6f)));
  if(!a->asleep&&dz<=0&&a->droop<.004f)a->droop=0;
  // emociones
  a->shock-=dt;a->rage-=dt*.17f;if(a->rage<0)a->rage=0;
  float wt=a->shock>0?1:0,at=smooth(.95f,1.45f,a->rage),st=a->shock>0?0:smooth(7.f,17.f,a->spd);
  a->s.wide+=(wt-a->s.wide)*(1-expf(-dt*(wt?26.f:3.2f)));
  a->s.anger+=(at-a->s.anger)*(1-expf(-dt*(at>a->s.anger?9.f:2.f)));
  a->s.squint+=(st-a->s.squint)*(1-expf(-dt*(st>a->s.squint?11.f:3.f)));
  a->s.breath=a->droop*sinf(a->t*1.45f);
  // direccion: dentro del ojo el iris cae bajo el cursor; fuera satura suavemente
  float gx=.60f*tanhf(tx*1.05f/.60f/1.13f),gy=ty>0?.27f*tanhf(ty/.27f/1.25f):.34f*tanhf(ty/.34f/1.25f);
  float el=(gx*gx)/(.60f*.60f)+(gy*gy)/(.34f*.34f);if(el>1){el=1/sqrtf(el);gx*=el;gy*=el;}
  if(a->droop>.05f){ // la mirada se cae; dormido, el ojo se mueve bajo el parpado (REM)
    a->rnext-=dt;if(a->rnext<=0){a->rnext=rnd()<.6f?.18f+.3f*rnd():1.5f+3*rnd();a->rx=(rnd()-.5f)*.75f;a->ry=(rnd()-.5f)*.25f;}
    float w=smooth(.05f,.6f,a->droop);gx=mixf(gx,a->asleep?a->rx:gx*.5f,w);gy=mixf(gy,a->asleep?a->ry:.16f,w);
  }
  a->snext-=dt;if(a->snext<=0){a->snext=.25f+1.3f*rnd();a->sx=(rnd()-.5f)*.022f;a->sy=(rnd()-.5f)*.014f;}
  float k=1-expf(-dt*17.f);a->s.gx+=(gx+a->sx+a->jx-a->s.gx)*k;a->s.gy+=(gy+a->sy+a->jy-a->s.gy)*k;
  if(a->st==0&&a->droop<.25f){a->next-=dt;
    // con compas claro el parpadeo espera a caer justo en el pulso
    int go=a->next<=0;if(go&&per>0&&a->next>-1.6f&&!a->wakeblinks){float r=fmodf(a->sinceBeat+.07f,per);go=r<dt*1.5f;}
    if(go){a->st=1;a->dbl=rnd()<.12f;}}
  if(a->st==1){a->ph+=dt/.085f;if(a->ph>=1){a->ph=1;a->st=2;a->hold=.035f;}}
  else if(a->st==2){a->hold-=dt;if(a->hold<=0&&!a->held)a->st=3;}
  else if(a->st==3){a->ph-=dt/.21f;if(a->ph<=0){a->ph=0;a->st=0;a->next=a->dbl?.09f:next_blink(a);a->dbl=0;if(a->wakeblinks>0){a->wakeblinks--;a->next=.16f;}}}
  float p=a->ph;a->s.close=a->st==3?p*p*(3-2*p)*.5f+.5f*p*p:p*p*(3-2*p);
  if(a->st==0)a->s.close=0;
  a->s.close=1-(1-a->s.close)*(1-a->droop);
  // pupila: se dilata con el cursor cerca, a oscuras (cerrado) y respira un poco
  float d=sqrtf(tx*tx+ty*ty),pt=.32f+.085f*expf(-d*d*.55f)+.010f*sinf(a->t*1.7f)+.007f*sinf(a->t*2.9f+1)+(a->ph>.7f||a->droop>.6f?.12f:0)-.085f*a->s.anger+(a->shock>.0f?-.09f:0)+.10f*(a->s.wide>.2f&&a->shock<=0);
  a->pbase+=(pt-a->pbase)*(1-expf(-dt*(pt>a->pbase?4.5f:6.f)));
  a->s.pupil=clampf(a->pbase+.105f*a->pb,.17f,.66f);
}
#endif
