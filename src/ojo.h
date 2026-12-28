// Nucleo del ojo: sombreado procedural + conversion a caracteres. Portable (sin Windows).
#ifndef OJO_H
#define OJO_H
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define SX 2            // muestras por celda en x
#define SY 4            // muestras por celda en y
#define NZ (SX*SY)
#define NG 95           // ASCII 32..126

typedef struct { float x, y, z; } V3;
static inline V3 v3(float x,float y,float z){V3 r={x,y,z};return r;}
static inline V3 vadd(V3 a,V3 b){return v3(a.x+b.x,a.y+b.y,a.z+b.z);}
static inline V3 vmul(V3 a,float s){return v3(a.x*s,a.y*s,a.z*s);}
static inline V3 vmulv(V3 a,V3 b){return v3(a.x*b.x,a.y*b.y,a.z*b.z);}
static inline float vdot(V3 a,V3 b){return a.x*b.x+a.y*b.y+a.z*b.z;}
static inline V3 vnorm(V3 a){return vmul(a,1.f/sqrtf(vdot(a,a)+1e-12f));}
static inline V3 vmix(V3 a,V3 b,float t){return vadd(vmul(a,1-t),vmul(b,t));}
static inline float clampf(float x,float a,float b){return x<a?a:x>b?b:x;}
static inline float mixf(float a,float b,float t){return a+(b-a)*t;}
static inline float smooth(float a,float b,float x){float t=clampf((x-a)/(b-a),0,1);return t*t*(3-2*t);}
static inline float gauss(float x,float s){x/=s;return expf(-x*x);}

// ---------- ruido ----------
#define NTX 512
static float g_noise[NTX*NTX];   // fbm periodico precalculado
static float g_vein[NTX*NTX];
static float g_iris[256*1024];   // [radio 256][angulo 1024]
static uint32_t rs=12345;
static float rnd(void){rs^=rs<<13;rs^=rs>>17;rs^=rs<<5;return (rs>>8)*(1.f/16777216.f);}
static float hash2(int x,int y,int s){uint32_t h=(uint32_t)x*374761393u+(uint32_t)y*668265263u+(uint32_t)s*2246822519u;h=(h^(h>>13))*1274126177u;h^=h>>16;return (h&0xffffff)/16777215.f;}
static float pnoise(float x,float y,int px,int py,int s){
  int ix=(int)floorf(x),iy=(int)floorf(y);float fx=x-ix,fy=y-iy;fx=fx*fx*(3-2*fx);fy=fy*fy*(3-2*fy);
  int x0=((ix%px)+px)%px,x1=(x0+1)%px,y0=((iy%py)+py)%py,y1=(y0+1)%py;
  return mixf(mixf(hash2(x0,y0,s),hash2(x1,y0,s),fx),mixf(hash2(x0,y1,s),hash2(x1,y1,s),fx),fy);
}
static inline float tex(const float*t,float u,float v){ // u,v en repeticiones de textura
  u=u*NTX+NTX*64.f;v=v*NTX+NTX*64.f;int x=(int)u,y=(int)v;float fx=u-x,fy=v-y;
  int x0=x&(NTX-1),x1=(x+1)&(NTX-1),y0=(y&(NTX-1))*NTX,y1=((y+1)&(NTX-1))*NTX;
  return mixf(mixf(t[y0+x0],t[y0+x1],fx),mixf(t[y1+x0],t[y1+x1],fx),fy);
}
static inline float itex(float rn,float a){ // rn 0..1, a en vueltas
  float r=clampf(rn,0,1)*254.f,u=(a+4.f)*1024.f;int ir=(int)r,iu=(int)u;float fr=r-ir,fu=u-iu;
  int u0=iu&1023,u1=(iu+1)&1023;const float*p=g_iris+ir*1024,*q=p+1024;
  return mixf(mixf(p[u0],p[u1],fu),mixf(q[u0],q[u1],fu),fr);
}

typedef struct { float x,y,ang,len,w,dark; } Hair;
#define NBROW 620
static Hair g_brow[NBROW];
#define NUP 150
#define NLO 78
typedef struct { float t,len,fan,curl,w; } Lash;
static Lash g_up[NUP],g_lo[NLO];

// pantalla capturada para el reflejo
#define RW 128
#define RH 72
static float g_scr[2][RH*RW][3];static volatile int g_sidx,g_son;static volatile float g_sgain=1;
static V3 scr_sample(float u,float v){ // 0..1
  const float (*t)[3]=(const float(*)[3])g_scr[g_sidx&1];
  float x=clampf(u*RW-.5f,0,RW-1.001f),y=clampf(v*RH-.5f,0,RH-1.001f);int i=(int)x,j=(int)y;float fx=x-i,fy=y-j;float o[3];
  for(int k=0;k<3;k++)o[k]=mixf(mixf(t[j*RW+i][k],t[j*RW+i+1][k],fx),mixf(t[(j+1)*RW+i][k],t[(j+1)*RW+i+1][k],fx),fy);
  return v3(o[0],o[1],o[2]);
}
// entrada: RW*RH BGRA de 8 bits
static void scr_set(const uint8_t*p){
  int b=!(g_sidx&1);float m=0;
  for(int i=0;i<RW*RH;i++){for(int k=0;k<3;k++){float v=p[i*4+2-k]/255.f;v=powf(v,2.0f);g_scr[b][i][k]=v;m+=v;}}
  m/=RW*RH*3;g_sgain=.62f/(.42f+m);g_sidx=b;
}
static float browY(float x){return -0.93f-0.13f*gauss(x-0.45f,0.75f)+0.10f*smooth(0.7f,1.6f,x);}

static void ojo_init(void){
  for(int y=0;y<NTX;y++)for(int x=0;x<NTX;x++){
    float v=0,a=.5f,s=0;int f=8;
    for(int o=0;o<6;o++){v+=a*pnoise(x*(float)f/NTX,y*(float)f/NTX,f,f,o);s+=a;a*=.6f;f*=2;}
    g_noise[y*NTX+x]=v/s;
  }
  for(int y=0;y<NTX;y++)for(int x=0;x<NTX;x++){
    float u=x/(float)NTX,w=y/(float)NTX;
    float wx=(tex(g_noise,u,w)-.5f)*.16f,wy=(tex(g_noise,u+.37f,w+.61f)-.5f)*.22f;
    float n=0;
    float a=pnoise((u+wx)*6,(w+wy)*14,6,14,77);n+=powf(1-fabsf(2*a-1),16);
    float b=pnoise((u+wx*1.4f)*13,(w+wy)*26,13,26,78);n+=.6f*powf(1-fabsf(2*b-1),14);
    g_vein[y*NTX+x]=clampf(n,0,1.2f);
  }
  for(int r=0;r<256;r++)for(int a=0;a<1024;a++){
    float rn=r/255.f,u=a/1024.f;
    float warp=(pnoise(u*24,rn*3,24,64,5)-.5f)*.022f+(pnoise(u*9,rn*2,9,64,6)-.5f)*.03f;
    float w=u+warp*(.3f+rn);
    float f=.50f*pnoise(w*95,rn*2.2f,95,64,1)+.32f*pnoise(w*190,rn*4,190,64,2)+.18f*pnoise(w*42,rn*1.5f,42,64,3);
    f=smooth(.22f,.78f,f);
    float cr=pnoise(w*20,rn*5+2,20,64,9);            // criptas
    f*=1-.55f*smooth(.62f,.85f,cr)*smooth(.1f,.3f,rn)*(1-smooth(.7f,.95f,rn));
    f*=1-.13f*smooth(.6f,1.f,sinf(rn*42+pnoise(u*8,0,8,4,11)*5))*smooth(.5f,.8f,rn); // surcos
    g_iris[r*1024+a]=f;
  }
  for(int i=0;i<NBROW;i++){
    float t=powf(rnd(),.9f),x=-1.35f+3.0f*t;
    float th=.115f*smooth(-.05f,.18f,t)*(1-.80f*smooth(.45f,1.f,t))+.012f;
    float v=(rnd()+rnd()-1.f);
    Hair h;h.x=x;h.y=browY(x)+v*th;
    float up=mixf(-1.25f,-.22f,smooth(0,.35f,t));      // direccion: sube y luego se tumba
    if(v<-.1f)up+=.38f*smooth(.2f,.6f,t); else up-=.12f;
    h.ang=up+(rnd()-.5f)*.35f;h.len=.13f+.10f*rnd();h.w=.0052f+.004f*rnd();h.dark=.55f+.4f*rnd();
    g_brow[i]=h;
  }
  for(int i=0;i<NUP;i++){Lash l;float t=(i+rnd()*.9f)/NUP;l.t=.07f+.915f*t;
    l.len=(.17f+.15f*smooth(0,.75f,t))*(.68f+.45f*rnd());l.fan=(rnd()-.5f)*.34f;l.curl=.8f+.4f*rnd();l.w=.0095f+.004f*rnd();g_up[i]=l;}
  for(int i=0;i<NLO;i++){Lash l;float c=floorf(i/3.f)*3+1.f;float t=(mixf(i,c,.45f)+rnd()*.6f)/NLO;l.t=.16f+.80f*t;
    l.len=(.075f+.075f*smooth(0,.7f,t))*(.65f+.6f*rnd());l.fan=(rnd()-.5f)*.3f;l.curl=.8f+.4f*rnd();l.w=.0062f+.002f*rnd();g_lo[i]=l;}
}

// ---------- estado ----------
typedef struct {
  float gx,gy;     // mirada (rad) derecha+, abajo+
  float close;     // 0 abierto, 1 cerrado
  float pupil;     // radio relativo .2-.6
  int   iris;      // 0 avellana 1 marron 2 azul 3 verde 4 gris
  int   mono;      // blanco y negro
  float wide,squint,anger;   // emociones 0..1
  float breath;              // respiracion dormido -1..1
  float talk,spark,sph;      // audio: voz, agudos, fase del destello
} EyeState;

typedef struct {
  int cols,rows,w,h;         // celdas / muestras
  float *hgt; V3 *col;       // buffers de muestras
  uint8_t *glyph; uint8_t (*rgb)[3];
  float ux,uy,ox,oy;         // muestra -> unidades
} Eye;

typedef void (*RowFn)(void*ctx,int y0,int y1);
typedef void (*ParFor)(RowFn fn,void*ctx,int n);

static void eye_resize(Eye*e,int cols,int rows,float cw,float ch){
  if(e->cols!=cols||e->rows!=rows){
    free(e->hgt);free(e->col);free(e->glyph);free(e->rgb);
    e->cols=cols;e->rows=rows;e->w=cols*SX;e->h=rows*SY;
    e->hgt=malloc(sizeof(float)*(e->w+2)*(e->h+2));e->col=malloc(sizeof(V3)*e->w*e->h);
    e->glyph=calloc(cols*rows,1);e->rgb=calloc(cols*rows,3);
  }
  float W=cols*cw,H=rows*ch,px=W/3.05f;if(H/1.98f<px)px=H/1.98f;
  e->ux=cw/SX/px;e->uy=ch/SY/px;e->ox=-W/2/px;e->oy=-H/2/px-.16f;
}
// centro del ojo en pixeles y pixeles por unidad
static void eye_center(const Eye*e,float cw,float ch,float*cx,float*cy,float*px){
  float p=cw/SX/e->ux;*px=p;*cx=-e->ox*p;*cy=-e->oy*p;
}

// ---------- parpados ----------
typedef struct { float yu,yl,ycr,yuo,win; } Lids;
static inline float brow_off(const EyeState*s,float x){
  float in=1-smooth(-1.3f,.7f,x);
  return s->anger*(.055f+.235f*in)-s->wide*(.075f+.02f*in)+s->squint*.035f+s->close*.016f+s->breath*.010f-s->talk*(.040f+.022f*in);
}
static inline Lids lids(const EyeState*s,float x){
  Lids L;float t=clampf((x+1)*.5f,0,1);
  float base=.105f-.13f*t-.035f*sinf(3.14159f*t);
  float up=powf(sinf(3.14159f*powf(t,.80f)),.72f),lo=powf(sinf(3.14159f*powf(t,1.18f)),.86f);
  float inn=1-smooth(0,.14f,t);                       // pico del lagrimal
  up*=1-.35f*inn;lo*=1-.35f*inn;
  float au=.375f-s->gy*.36f,al=.285f+clampf(s->gy,-.3f,.4f)*.24f;
  au+=s->wide*.155f-s->squint*.17f-s->anger*(.075f+.21f*(1-smooth(-.9f,.5f,x)));
  al+=s->wide*.025f-s->squint*.115f-s->anger*.055f;
  au+=s->talk*.028f;al-=s->talk*.018f;
  if(au<.05f)au=.05f;
  float yuo=base-au*up,ylo=base+al*lo,yc=base+.215f*lo;
  float c=s->close;
  L.yuo=yuo;L.yu=mixf(yuo,yc,c);L.yl=mixf(ylo,yc,c);
  if(x<-1||x>1){L.yu=L.yl=base;L.yuo=base;}
  float cx=x-.05f;
  float ycOpen=-.545f-.10f*s->gy+.30f*cx*cx+.055f*cx; // pliegue del parpado
  L.ycr=fminf(ycOpen+c*.055f+brow_off(s,x)*.62f,yuo-.035f*(1-c));
  L.win=smooth(-1.12f,-.75f,x)*(1-smooth(1.02f,1.42f,x));
  return L;
}

static const V3 LDIR={-.42f,-.62f,.66f};

typedef struct { Eye*e; const EyeState*s; Lids*lc; V3 F,R,U; } Ctx;

static float skin_height(const EyeState*s,const Lids*L,float x,float y){
  float h=0;
  float bo=brow_off(s,x);
  h+=.26f*gauss(y-bo+1.02f,.34f)*(1-.25f*smooth(.8f,1.8f,x));      // arco de la ceja
  h+=.55f*smooth(-1.05f,-2.1f,x+.12f*y);                         // nariz
  h+=.20f*smooth(.45f,1.25f,y);                                  // pomulo
  h-=.16f*smooth(1.1f,2.2f,x);
  h-=.13f*gauss(x+1.12f,.24f)*gauss(y+.12f,.42f);                // cuenca interior
  h+=.40f*expf(-(x*x*.75f+(y-.02f)*(y-.02f)*1.7f));
  if(s->close>.3f){float qx=x-s->gx*1.15f,qy=y-.06f-s->gy*1.0f;h+=.045f*smooth(.3f,1,s->close)*expf(-(qx*qx+qy*qy)*9.f);} // cornea bajo el parpado
  if(s->anger>.01f&&x<-.7f){float q=x+1.30f+.22f*(y+.8f);h-=.075f*s->anger*(gauss(q,.045f)+.7f*gauss(q+.17f,.04f))*gauss(y+.82f,.30f);} // ceno
  if(s->squint+s->anger>.01f){float q=y-L->yl;h+=.028f*(s->squint+.6f*s->anger)*gauss(q-.12f,.06f)*L->win;}              // globo ocular
  float d=y-L->ycr;
  h+=.060f*L->win*(1-smooth(-.050f,.045f,d))*smooth(-.55f,-.02f,d+.0f*x);  // pliegue
  float dl=y-L->yl;
  h+=.020f*gauss(dl-.075f,.05f)*L->win;                          // borde inferior
  h-=.028f*gauss(dl-.235f-.10f*x*-1.f*.5f,.075f)*L->win;         // ojera
  // arruguitas del parpado inferior y patas de gallo
  float n=tex(g_noise,x*.23f,y*.23f)-.5f;
  float wr=sinf((dl+.10f*x*x*.5f+n*.12f)*62.f);
  h+=.0021f*wr*smooth(.03f,.10f,dl)*(1-smooth(.22f,.42f,dl))*L->win;
  if(x>.9f){float a=atan2f(y-.02f,x-.72f);h+=.0045f*sinf(a*19.f+n*5)*smooth(1.0f,1.2f,x)*(1-smooth(1.35f,1.75f,x))*(1-smooth(.5f,.8f,fabsf(a)));}
  float wu=sinf((d*1.0f+n*.10f)*75.f);
  h+=.0013f*wu*smooth(.02f,.08f,d)*L->win;
  h+=.009f*(tex(g_noise,x*.9f+.3f,y*.9f)-.5f)+.0055f*(tex(g_noise,x*2.3f,y*2.3f+.4f)-.5f); // poros
  return h;
}

static void pass_height(void*c,int y0,int y1){
  Ctx*k=c;Eye*e=k->e;int W=e->w+2;
  for(int j=y0;j<y1;j++){float y=e->oy+(j-.5f)*e->uy;
    for(int i=0;i<W;i++){float x=e->ox+(i-.5f)*e->ux;e->hgt[j*W+i]=skin_height(k->s,&k->lc[i],x,y);}}
}

static const V3 IRIS_IN[5]={{.86f,.52f,.20f},{.62f,.34f,.15f},{.82f,.72f,.48f},{.80f,.62f,.24f},{.70f,.70f,.66f}};
static const V3 IRIS_OUT[5]={{.36f,.46f,.30f},{.34f,.17f,.08f},{.30f,.52f,.76f},{.28f,.54f,.32f},{.46f,.54f,.60f}};

// entorno reflejado en la cornea: ventana + cielo suave
static float envmap(V3 r){
  if(r.z<-.3f)return 0;
  float u=r.x/(r.z+1.0f),v=r.y/(r.z+1.0f);           // proyeccion estereografica
  float a=u+.30f+.10f*v,b=v+.36f;
  float win=smooth(.150f,.128f,fabsf(a))*smooth(.175f,.150f,fabsf(b));
  win*=1-.80f*gauss(a-.005f,.014f);win*=1-.80f*gauss(b+.02f,.014f);
  float soft=.055f*smooth(.15f,-.65f,v)*(1-smooth(.5f,.95f,fabsf(u)));
  float low=.10f*smooth(.13f,.07f,sqrtf((u-.33f)*(u-.33f)+(v-.40f)*(v-.40f)));
  return win*1.55f+soft+low;
}

static V3 shade_ball(const Ctx*k,const Lids*L,float x,float y){
  const EyeState*s=k->s;const float R=1.13f,ri=.405f;
  float r2=x*x+y*y,z=sqrtf(fmaxf(R*R-r2,.02f));
  V3 N=vnorm(v3(x,y,z));
  float u=vdot(N,k->R)*R,v=vdot(N,k->U)*R,w=vdot(N,k->F);
  float rho=sqrtf(u*u+v*v);if(w<0)rho=9;
  // --- esclerotica ---
  V3 lp=LDIR;float nl=vdot(N,vnorm(lp));
  float dif=.24f+.86f*clampf(nl*.75f+.25f,0,1);
  float vein=tex(g_vein,u*.30f+.13f,v*.30f+.41f)*(1+.9f*s->anger);
  float edge=smooth(.40f,1.0f,fabsf(x));
  V3 sc=v3(.90f,.865f,.835f);
  sc=vmix(sc,v3(.80f,.52f,.46f),.42f*edge*edge+.10f*smooth(.10f,.0f,L->yl-y));
  float va=vein*(.10f+.62f*smooth(ri+.03f,.95f,rho));
  sc=vmix(sc,v3(.66f,.16f,.13f),clampf(va,0,.75f));
  sc=vmix(sc,v3(.86f,.60f,.55f),.48f*s->anger);
  sc=vmul(sc,.94f+.12f*tex(g_noise,u*.4f,v*.4f));
  V3 c=vmul(sc,dif);
  // --- iris ---
  float im=1-smooth(ri-.022f,ri+.020f,rho);
  c=vmul(c,1-.22f*gauss(rho-ri-.015f,.05f));
  if(im>0){
    // refraccion: el iris esta hundido tras la cornea
    float par=.085f*(1-smooth(ri*.55f,ri,rho));
    float iu=u+k->R.z*par,iv=v+k->U.z*par;
    float ir=sqrtf(iu*iu+iv*iv)/ri,ia=atan2f(iv,iu)*(1/6.2831853f);
    float pr=s->pupil*(1+.018f*sinf(ia*6.2831f*3+1)+.012f*sinf(ia*6.2831f*7));
    float t=clampf((ir-pr)/(1.f-pr),0,1);
    float f=itex(t,ia),f2=itex(t*.6f+.3f,ia*1.f+.37f);
    float jag=(f2-.5f)*.16f;
    V3 ic=vmix(IRIS_IN[s->iris],IRIS_OUT[s->iris],smooth(.16f,.50f,t+jag));
    float br=.24f+1.12f*f*f+.30f*gauss(t-.27f-jag*.5f,.075f);     // fibras + collarete
    if(s->spark>.01f)br+=1.5f*s->spark*smooth(.60f,.92f,itex(t*.45f+.25f,ia+s->sph))*smooth(.05f,.3f,t);  // destellos
    br*=1-.80f*smooth(.72f,1.02f,ir);                               // anillo limbar
    br*=.55f+.45f*smooth(0,.10f,t);
    float lx=lp.x,ly=lp.y;float cau=-(u*lx+v*ly)/ri;               // luz concentrada en el lado opuesto
    br*=.92f+.62f*clampf(cau,-.5f,1.f);
    ic=vmul(ic,br*1.02f);
    float pm=1-smooth(pr-.035f,pr+.030f,ir);
    ic=vmix(ic,v3(.006f,.006f,.008f),pm);
    c=vmix(c,ic,im);
  }
  // sombra del parpado superior y pestanas
  float du=y-L->yu;
  float sh=mixf(.20f,1.f,smooth(-.01f,.205f,du));
  sh*=mixf(.72f,1.f,smooth(0,.07f,L->yl-y));
  sh*=mixf(.42f,1.f,smooth(1.03f,.58f,fabsf(x)));
  c=vmulv(c,v3(sh,sh*.985f+.0f,sh*.975f));
  // --- cornea / pelicula lagrimal ---
  float bulge=smooth(ri*1.16f,ri*.75f,rho);
  float ku=u*(.55f+1.0f*bulge),kv=v*(.55f+1.0f*bulge);
  V3 Nc=vnorm(vadd(N,vmul(vadd(vmul(k->R,ku),vmul(k->U,kv)),bulge*.95f)));
  V3 Rf=v3(2*Nc.z*Nc.x,2*Nc.z*Nc.y,2*Nc.z*Nc.z-1);
  float en=envmap(Rf)*(1-.92f*smooth(ri*.60f,ri*.82f,rho));
  float cm=smooth(ri*1.12f,ri*.98f,rho);
  if(g_son){ // tu pantalla, deformada por la curvatura
    float uu=Rf.x/(Rf.z+1),vv=Rf.y/(Rf.z+1)+.06f;
    float px=uu/(1.30f)+.5f,py=vv/(.76f)+.5f;
    float mk=smooth(0,.035f,px)*smooth(1,.965f,px)*smooth(0,.05f,py)*smooth(1,.95f,py)*(1-smooth(ri*.70f,ri*.84f,rho));
    if(mk>0&&Rf.z>-.2f){V3 q=vmul(scr_sample(px,py),g_sgain);
      c=vmul(c,1-.30f*mk);c=vadd(c,vmul(vadd(q,v3(.012f,.014f,.02f)),mk*.62f*smooth(-.0f,.07f,du)));}
  }else c=vadd(c,vmul(v3(.95f,.98f,1.0f),en*cm*smooth(-.0f,.07f,du)));
  // brillo humedo en la esclerotica
  float wob=(tex(g_noise,x*.8f,y*.8f)-.5f)*.35f;
  V3 Nw=vnorm(v3(N.x+wob,N.y+wob*.7f,N.z));V3 H=vnorm(vadd(vnorm(lp),v3(0,0,1)));
  c=vadd(c,vmul(v3(1,1,1),.30f*powf(clampf(vdot(Nw,H),0,1),180)*(1-cm)));
  return c;
}

static void pass_shade(void*cc,int y0,int y1){
  Ctx*k=cc;Eye*e=k->e;const EyeState*s=k->s;int W=e->w+2;V3 L0=vnorm(LDIR);V3 H=vnorm(vadd(L0,v3(0,0,1)));
  float aa=e->uy*.75f;
  for(int j=y0;j<y1;j++){float y=e->oy+(j+.5f)*e->uy;
   for(int i=0;i<e->w;i++){float x=e->ox+(i+.5f)*e->ux;const Lids*L=&k->lc[i+1];
    float in=smooth(-aa,aa,y-L->yu)*smooth(-aa,aa,L->yl-y);
    if(x<-1||x>1)in=0;
    V3 c=v3(0,0,0);
    if(in<1){
      const float*h=e->hgt+(j+1)*W+i+1;
      float dx=(h[1]-h[-1])/(2*e->ux),dy=(h[W]-h[-W])/(2*e->uy);
      V3 N=vnorm(v3(-dx,-dy,1));
      float nl=vdot(N,L0);nl=nl-(.665f-nl)*.22f;nl=.5f*(nl+sqrtf(nl*nl+.03f));float r=clampf(nl*.80f+.20f,0,1),g=clampf(nl*.90f+.10f,0,1),b=clampf(nl*.94f+.06f,0,1);
      float n1=tex(g_noise,x*.35f+.2f,y*.35f),n2=tex(g_noise,x*1.7f,y*1.7f+.3f);
      V3 a=v3(.80f,.575f,.465f);
      float dc=fminf(fabsf(y-L->yu),fabsf(y-L->yl));
      float nrl=gauss(fmaxf(0,dc),.20f)*L->win;
      a=vmix(a,v3(.66f,.38f,.32f),.55f*nrl);                       // enrojecido alrededor
      a=vmix(a,v3(.58f,.40f,.37f),.45f*gauss(y-L->yl-.20f,.15f)*L->win);
      a=vmul(a,.80f+.28f*n1+.16f*n2);
      float fr=smooth(.70f,.80f,tex(g_noise,x*.8f+.7f,y*.8f+.1f));a=vmix(a,v3(.50f,.29f,.20f),.45f*fr);
      float amb=.15f+.05f*N.z;
      c=v3(a.x*(amb*1.12f+.86f*r),a.y*(amb+.84f*g),a.z*(amb*.92f+.84f*b));
      // oclusion: pliegue, linea de pestanas, comisuras
      float d=y-L->ycr;
      float ao=1-(.62f-.25f*s->close)*L->win*(.65f+.5f*tex(g_noise,x*.5f,.7f))*gauss(d-.008f,.026f+.016f*s->close)-.30f*L->win*smooth(0,.03f,d)*gauss(d,.09f);
      ao*=1-.50f*gauss(fmaxf(0,L->yu-y),.030f)*(y<L->yu+.02f)*smooth(-1.f,-.9f,x)*smooth(1.0f,.93f,x);
      ao*=1-.30f*gauss(x+1.10f,.16f)*gauss(y-.02f,.24f);
      ao*=1-.42f*gauss(x-1.03f,.10f)*gauss(y+.02f-.10f*(x-1),.05f);
      ao*=1-.28f*gauss(y+.62f,.22f)*gauss(x+.75f,.45f);
      c=vmul(c,clampf(ao,.05f,1));
      float sp=powf(clampf(vdot(N,H),0,1),26)*(.10f+.16f*n2);
      c=vadd(c,vmul(v3(1,.95f,.9f),sp*ao));
      // borde humedo del parpado inferior
      float dl=y-L->yl;
      if(x>-1.0f&&x<1.0f&&dl>-aa){
        float wl=(1-smooth(.020f,.042f,dl))*smooth(-1.0f,-.93f,x)*smooth(1.0f,.93f,x)*(1-.9f*smooth(.7f,1,s->close));
        V3 wc=vmul(v3(.86f,.56f,.50f),.52f+.35f*clampf(.6f+.5f*x*-LDIR.x*-1,0,1));
        c=vmix(c,wc,wl);
        c=vadd(c,vmul(v3(1,1,1),.34f*wl*gauss(dl-.010f,.007f)*(.35f+.9f*n1)*(.4f+.6f*smooth(.75f,-.3f,fabsf(x+.1f)))));
      }
      // lente cerrado: linea de cierre
      if(s->close>.8f&&x>-1&&x<1)c=vmul(c,1-.75f*smooth(.8f,1,s->close)*gauss(y-L->yl,.013f));
    }
    if(in>0){
      V3 b=shade_ball(k,L,x,y);
      // caruncula
      float qx=(x+.955f)/.115f,qy=(y-.085f)/.085f,q=sqrtf(qx*qx+qy*qy);
      float cm=1-smooth(.75f,1.05f,q);
      float pl=(1-smooth(-.86f,-.76f,x+.6f*(y-.08f)*(y-.08f)));
      b=vmix(b,vmul(v3(.80f,.50f,.45f),.72f),.55f*pl);
      if(cm>0){float hz=sqrtf(fmaxf(0,1-q*q*.8f));float nn=tex(g_noise,x*2.1f,y*2.1f);
        V3 cc2=vmul(v3(.82f,.44f,.38f),.45f+.42f*hz+.25f*(nn-.5f));
        cc2=vadd(cc2,vmul(v3(1,1,1),.55f*smooth(.62f,.80f,nn)*hz));
        b=vmix(b,cc2,cm);}
      // menisco lagrimal
      float m=L->yl-y;b=vadd(b,vmul(v3(1,1,1),.30f*gauss(m-.012f,.008f)*smooth(.9f,.5f,fabsf(x))*(.3f+tex(g_noise,x*.9f,.2f))));
      c=vmix(c,b,in);
    }
    // vineta
    float vg=(1.02f-.20f*smooth(-.2f,1.7f,x))*(1-.62f*smooth(.70f,2.0f,sqrtf(x*x*.62f+y*y*1.5f)));
    e->col[j*e->w+i]=vmul(c,vg);
   }}
}

// trazo curvo (bezier cuadratica) que oscurece; antialias por distancia
static void stroke(Eye*e,float x0,float y0,float x1,float y1,float x2,float y2,float w,float dark,V3 tint){
  float ix=1/e->ux,iy=1/e->uy;float len=fabsf(x2-x0)+fabsf(y2-y0)+fabsf(x1-x0);
  int n=(int)(len*iy*1.1f)+3;float pxr=.5f*(e->ux+e->uy);
  for(int q=0;q<=n;q++){float t=q/(float)n,a=(1-t)*(1-t),b=2*t*(1-t),c=t*t;
    float x=a*x0+b*x1+c*x2,y=a*y0+b*y1+c*y2,hw=.5f*w*(1-t*.92f);
    float al=dark,r=hw;if(r<pxr*.5f){al*=r/(pxr*.5f);r=pxr*.5f;}
    al=1-powf(1-fminf(al,.98f),1.15f/1.1f);
    float ex=r+pxr*.5f;
    int i0=(int)floorf((x-ex-e->ox)*ix),i1=(int)((x+ex-e->ox)*ix),j0=(int)floorf((y-ex-e->oy)*iy),j1=(int)((y+ex-e->oy)*iy);
    if(i0<0)i0=0;if(j0<0)j0=0;if(i1>=e->w)i1=e->w-1;if(j1>=e->h)j1=e->h-1;
    for(int j=j0;j<=j1;j++)for(int i=i0;i<=i1;i++){
      float dx=e->ox+(i+.5f)*e->ux-x,dy=e->oy+(j+.5f)*e->uy-y,d=sqrtf(dx*dx+dy*dy);
      float cov=clampf((r-d)/pxr+.5f,0,1)*al;if(cov<=0)continue;
      V3*p=&e->col[j*e->w+i];*p=vmix(*p,tint,cov);
    }}
}

static void draw_hairs(Eye*e,const EyeState*s,float time){
  V3 bt=v3(.055f,.036f,.026f),lt=v3(.012f,.009f,.008f);
  for(int i=0;i<NBROW;i++){Hair H=g_brow[i],*h=&H;H.y+=brow_off(s,H.x);H.ang+=.22f*s->anger*(1-smooth(-1.2f,.3f,H.x));float cx=cosf(h->ang),sy=sinf(h->ang);
    float x2=h->x+cx*h->len,y2=h->y+sy*h->len+.02f;
    stroke(e,h->x,h->y,h->x+cx*h->len*.5f,h->y+sy*h->len*.62f,x2,y2,h->w*1.7f,h->dark*.8f,bt);}
  float c=s->close;
  for(int i=0;i<NLO;i++){Lash*l=&g_lo[i];float x=-1+2*l->t;Lids L=lids(s,x);
    float y=L.yl+.034f*(1-.5f*c),f=(x-.0f)*.62f+l->fan;
    stroke(e,x,y,x+f*l->len*.25f,y+l->len*.62f,x+f*l->len*1.15f,y+l->len*.95f*l->curl,l->w,.80f,lt);}
  for(int i=0;i<NUP;i++){Lash*l=&g_up[i];float x=-1+2*l->t;Lids L=lids(s,x);
    float y=L.yu-.006f,f=(x+.08f)*.78f+l->fan;
    float lift=mixf(-.86f,.80f,smooth(0,1,c))+s->gy*.35f*(1-c);      // abiertas suben, cerradas bajan
    float mid=mixf(.10f,.62f,c);
    float ln=l->len*(1-.25f*sinf(3.14159f*c));                       // escorzo a mitad del parpadeo
    stroke(e,x,y,x+f*ln*.42f,y+mid*ln*.8f,x+f*ln*1.05f,y+lift*ln*l->curl,l->w,.93f,lt);}
  (void)time;
}

// ---------- caracteres ----------
static float g_gz[NG][NZ];static float g_gm[NG];static int g_use[NG],g_nuse;static float g_maxd;
static void ramp_build(void);
// cov: NG glifos de cw*ch bytes
static void glyphs_analyze(const uint8_t*cov,int cw,int ch){
  g_maxd=0;
  for(int g=0;g<NG;g++){const uint8_t*p=cov+g*cw*ch;float cnt[NZ]={0};memset(g_gz[g],0,sizeof g_gz[g]);g_gm[g]=0;
    for(int y=0;y<ch;y++)for(int x=0;x<cw;x++){
      // reparto con solape parcial para celdas pequenas
      for(int zy=0;zy<SY;zy++)for(int zx=0;zx<SX;zx++){
        float ax=fmaxf(x,zx*(float)cw/SX),bx=fminf(x+1,(zx+1)*(float)cw/SX),ay=fmaxf(y,zy*(float)ch/SY),by=fminf(y+1,(zy+1)*(float)ch/SY);
        if(bx<=ax||by<=ay)continue;float a=(bx-ax)*(by-ay);g_gz[g][zy*SX+zx]+=a*p[y*cw+x]/255.f;cnt[zy*SX+zx]+=a;}}
    for(int z=0;z<NZ;z++){g_gz[g][z]/=cnt[z];g_gm[g]+=g_gz[g][z]/NZ;}
    if(g_gm[g]>g_maxd)g_maxd=g_gm[g];}
  ramp_build();const char*set=" .:-=+*#%@,'`~^\"_/\\|()<>vxLJYTVX&$8";g_nuse=0;
  for(const char*q=set;*q;q++)g_use[g_nuse++]=*q-32;
}

static int g_ramp[16],g_nr;
static void ramp_build(void){const char*q=" .:-=+*#%@";g_nr=0;for(;*q;q++)g_ramp[g_nr++]=*q-32;}
static inline float tone(float v){v*=1.38f;v=v*(1+v*.22f)/(1+v*.50f);return v<=0?0:powf(v,1/1.65f);}
static void pass_ascii(void*cc,int y0,int y1){
  Ctx*k=cc;Eye*e=k->e;
  for(int cy=y0;cy<y1;cy++)for(int cx=0;cx<e->cols;cx++){
    float z[NZ],m=0,mx=0,mn=1;V3 c=v3(0,0,0);
    for(int j=0;j<SY;j++)for(int i=0;i<SX;i++){V3 p=e->col[(cy*SY+j)*e->w+cx*SX+i];c=vadd(c,p);
      float l=clampf(tone(.30f*p.x+.56f*p.y+.14f*p.z),0,1);z[j*SX+i]=l;m+=l/NZ;if(l>mx)mx=l;if(l<mn)mn=l;}
    int best;
    // zona lisa: rampa clasica con una pizca de grano; bordes: glifo que mejor calca la forma
    float con=mx-mn;
    if(con<.20f){
      float gr=(hash2(cx,cy,3)-.5f);
      float t=g_maxd*(powf(m,.80f)*1.16f+gr*.13f*(.25f+m)),bd=9;best=0;for(int q=0;q<g_nr;q++){float d=fabsf(g_gm[g_ramp[q]]-t);if(d<bd){bd=d;best=g_ramp[q];}}
    }else{
      float D[NZ],dm=0;for(int q=0;q<NZ;q++){float v=clampf(m*1.12f+(z[q]-m)*1.8f,0,1);D[q]=v*g_maxd;dm+=D[q]/NZ;}
      float bd=1e9f;best=0;
      for(int n=0;n<g_nuse;n++){int g=g_use[n];float dd=g_gm[g]-dm,s=dd*dd*NZ*1.5f;if(s>=bd)continue;
        for(int q=0;q<NZ;q++){float t=g_gz[g][q]-D[q];s+=t*t;}
        if(s<bd){bd=s;best=g;}}
    }
    e->glyph[cy*e->cols+cx]=(uint8_t)best;
    float lum=.30f*c.x+.56f*c.y+.14f*c.z+1e-5f;V3 h=vmul(c,1/lum);
    float want=powf(m,1.22f)*1.10f,have=g_gm[best]/g_maxd+.03f,I=want/have;if(con>=.20f)I=I*.45f+.55f*(.05f+1.05f*mx);I=clampf(I,.03f,1);
    float sat=k->s->mono?0.f:.62f;
    float r=I*mixf(1,h.x,sat),g=I*mixf(1,h.y,sat),b=I*mixf(1,h.z,sat);
    float over=fmaxf(1.f,fmaxf(r,fmaxf(g,b)));r/=over;g/=over;b/=over;
    uint8_t*o=e->rgb[cy*e->cols+cx];o[0]=(uint8_t)(clampf(r,0,1)*255);o[1]=(uint8_t)(clampf(g,0,1)*255);o[2]=(uint8_t)(clampf(b,0,1)*255);
  }
}

static void eye_render(Eye*e,const EyeState*s,float time,ParFor par){
  Ctx k;k.e=e;k.s=s;k.lc=malloc(sizeof(Lids)*(e->w+2));
  for(int i=0;i<e->w+2;i++)k.lc[i]=lids(s,e->ox+(i-.5f)*e->ux);
  float a=s->gx,b=s->gy;
  k.F=v3(sinf(a)*cosf(b),sinf(b),cosf(a)*cosf(b));
  k.R=v3(cosf(a),0,-sinf(a));
  k.U=v3(-sinf(a)*sinf(b),cosf(b),-cosf(a)*sinf(b));
  par(pass_height,&k,e->h+2);par(pass_shade,&k,e->h);
  draw_hairs(e,s,time);
  par(pass_ascii,&k,e->rows);
  free(k.lc);
}

// pinta la rejilla en un framebuffer BGRA
#ifndef BG
#define BG 30
#endif
typedef struct{Eye*e;const uint8_t*cov;int cw,ch;uint32_t*fb;int W,H;float bg;}Blit;
static void pass_blit(void*c,int y0,int y1){
  Blit*b=c;Eye*e=b->e;
  for(int r=y0;r<y1;r++)for(int y=0;y<b->ch;y++){int Y=r*b->ch+y;if(Y>=b->H)break;uint32_t*d=b->fb+(size_t)Y*b->W;
    for(int q=0;q<e->cols;q++){const uint8_t*g=b->cov+(e->glyph[r*e->cols+q]*b->ch+y)*b->cw,*o=e->rgb[r*e->cols+q];
      for(int x=0;x<b->cw;x++){int X=q*b->cw+x;if(X>=b->W)break;uint32_t a=BG+g[x]*(256-BG)/255;
        d[X]=((o[0]*a>>8)<<16)|((o[1]*a>>8)<<8)|(o[2]*a>>8);}}}
}
#endif
