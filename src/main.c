#define WIN32_LEAN_AND_MEAN
#define UNICODE
#define _UNICODE
#include <windows.h>
#include <windowsx.h>
#include <dwmapi.h>
#include <mmsystem.h>
#define COBJMACROS
#include <initguid.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <stdio.h>
#include <wchar.h>
#include "anim.h"

// ---- hilos ----
#define MAXT 16
static int nth;static HANDLE sgo[MAXT],sdone;static RowFn jf;static void*jc;static int jcnt;static volatile LONG jnext;
static void chew(void){int step=jcnt/(nth*4)+1;for(;;){int a=InterlockedExchangeAdd(&jnext,step);if(a>=jcnt)return;jf(jc,a,a+step>jcnt?jcnt:a+step);}}
static DWORD WINAPI worker(void*p){int i=(int)(intptr_t)p;for(;;){WaitForSingleObject(sgo[i],INFINITE);chew();ReleaseSemaphore(sdone,1,NULL);}}
static void par(RowFn f,void*c,int n){jf=f;jc=c;jcnt=n;jnext=0;for(int i=1;i<nth;i++)SetEvent(sgo[i]);chew();for(int i=1;i<nth;i++)WaitForSingleObject(sdone,INFINITE);}
static void par_init(void){SYSTEM_INFO si;GetSystemInfo(&si);nth=si.dwNumberOfProcessors;if(nth>MAXT)nth=MAXT;if(nth<1)nth=1;
  sdone=CreateSemaphoreW(NULL,0,MAXT,NULL);for(int i=1;i<nth;i++){sgo[i]=CreateEventW(NULL,FALSE,FALSE,NULL);CreateThread(NULL,0,worker,(void*)(intptr_t)i,0,NULL);}}

static HWND hw;static volatile int refl=1;static Eye eye;static Anim an;static uint32_t*fb;static int W,H,cw,ch,columns=256,modal,full,topm;
static uint8_t*cov;static WINDOWPLACEMENT wp={sizeof wp};static WCHAR ini[MAX_PATH];

// captura la pantalla en miniatura (solo en memoria) para el reflejo; hilo aparte para no frenar el dibujo
static DWORD WINAPI grab(void*u){
  BITMAPINFO bi={0};bi.bmiHeader.biSize=sizeof bi.bmiHeader;bi.bmiHeader.biWidth=RW;bi.bmiHeader.biHeight=-RH;bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;
  uint8_t*px;HDC dc=CreateCompatibleDC(NULL);HBITMAP bm=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,(void**)&px,NULL,0);SelectObject(dc,bm);
  SetStretchBltMode(dc,HALFTONE);SetBrushOrgEx(dc,0,0,NULL);
  for(;;){
    if(!refl||!hw||IsIconic(hw)){g_son=0;Sleep(150);continue;}
    MONITORINFO mi={sizeof mi};HDC sc=GetDC(NULL);int ok=0;
    if(sc&&GetMonitorInfoW(MonitorFromWindow(hw,MONITOR_DEFAULTTONEAREST),&mi)){RECT r=mi.rcMonitor;
      ok=StretchBlt(dc,0,0,RW,RH,sc,r.left,r.top,r.right-r.left,r.bottom-r.top,SRCCOPY);GdiFlush();}
    if(sc)ReleaseDC(NULL,sc);
    if(ok)scr_set(px);g_son=ok&&refl;Sleep(80);
  }
}
// ---- audio (WASAPI). which 0: lo que suena en el PC (loopback), 1: microfono. Solo se analiza en memoria.
static Ana ana[2];static volatile int aLevel=2,mic=0;static const float AL[4]={0,.5f,1,1.7f};
static int a_want(int w){return aLevel>0&&(w==0||mic);}
static void capture(int w,IMMDeviceEnumerator*en){
  IMMDevice*d=NULL,*d2=NULL;IAudioClient*c=NULL;IAudioCaptureClient*cc=NULL;WAVEFORMATEX*f=NULL;WCHAR*id=NULL,*id2;Ana*a=&ana[w];
  EDataFlow fl=w?eCapture:eRender;ERole role=w?eCommunications:eConsole;
  if(FAILED(IMMDeviceEnumerator_GetDefaultAudioEndpoint(en,fl,role,&d)))goto end;
  if(FAILED(IMMDevice_GetId(d,&id)))goto end;
  if(FAILED(IMMDevice_Activate(d,&IID_IAudioClient,CLSCTX_ALL,NULL,(void**)&c)))goto end;
  if(FAILED(IAudioClient_GetMixFormat(c,&f)))goto end;
  if(FAILED(IAudioClient_Initialize(c,AUDCLNT_SHAREMODE_SHARED,w?0:AUDCLNT_STREAMFLAGS_LOOPBACK,2000000,0,f,NULL)))goto end;
  if(FAILED(IAudioClient_GetService(c,&IID_IAudioCaptureClient,(void**)&cc)))goto end;
  if(FAILED(IAudioClient_Start(c)))goto end;
  int fp=f->wFormatTag==WAVE_FORMAT_IEEE_FLOAT||(f->wFormatTag==WAVE_FORMAT_EXTENSIBLE&&((WAVEFORMATEXTENSIBLE*)f)->SubFormat.Data1==3);
  int ch=f->nChannels,bits=f->wBitsPerSample,use=ch<2?1:2;float sr=(float)f->nSamplesPerSec;ana_init(a,sr);
  DWORD last=GetTickCount(),chk=last;
  while(a_want(w)){
    UINT32 n=0;HRESULT h;int got=0;
    while(SUCCEEDED(h=IAudioCaptureClient_GetNextPacketSize(cc,&n))&&n){BYTE*p;UINT32 k;DWORD fg;
      h=IAudioCaptureClient_GetBuffer(cc,&p,&k,&fg,NULL,NULL);if(FAILED(h))break;
      for(UINT32 i=0;i<k;i++){float v=0;if(!(fg&AUDCLNT_BUFFERFLAGS_SILENT))for(int q=0;q<use;q++){const BYTE*z=p+(size_t)i*f->nBlockAlign+q*(bits/8);
          if(fp&&bits==32)v+=*(const float*)z;else if(bits==16)v+=*(const short*)z/32768.f;else if(bits==32)v+=*(const int*)z/2147483648.f;
          else if(bits==24)v+=(float)((int)((unsigned)z[0]<<8|(unsigned)z[1]<<16|(unsigned)z[2]<<24)/2147483648.0);}
        ana_feed(a,v/use);}
      got+=k;h=IAudioCaptureClient_ReleaseBuffer(cc,k);if(FAILED(h))break;}
    if(FAILED(h))break;                         // dispositivo desconectado: reabrir
    DWORD now=GetTickCount();
    if(got)last=now;else if(now-last>60){int z=(int)(sr*(now-last)/1000);for(int i=0;i<z;i++)ana_feed(a,0);last=now;} // sin sonido no llegan paquetes
    if(now-chk>1500){chk=now;int same=0;        // cambio de altavoces a cascos, etc.
      if(SUCCEEDED(IMMDeviceEnumerator_GetDefaultAudioEndpoint(en,fl,role,&d2))){if(SUCCEEDED(IMMDevice_GetId(d2,&id2))){same=!wcscmp(id,id2);CoTaskMemFree(id2);}IMMDevice_Release(d2);}
      if(!same)break;}
    Sleep(8);
  }
  IAudioClient_Stop(c);
end:
  ana_zero(a);if(cc)IAudioCaptureClient_Release(cc);if(f)CoTaskMemFree(f);if(c)IAudioClient_Release(c);if(id)CoTaskMemFree(id);if(d)IMMDevice_Release(d);
}
static DWORD WINAPI hear_thread(void*u){int w=(int)(intptr_t)u;IMMDeviceEnumerator*en=NULL;CoInitializeEx(NULL,COINIT_MULTITHREADED);
  for(;;){if(!a_want(w)){Sleep(120);continue;}
    if(!en&&FAILED(CoCreateInstance(&CLSID_MMDeviceEnumerator,NULL,CLSCTX_ALL,&IID_IMMDeviceEnumerator,(void**)&en))){en=NULL;Sleep(2000);continue;}
    capture(w,en);Sleep(400);}}
static void make_atlas(void){
  free(cov);cov=malloc(NG*cw*ch);
  BITMAPINFO bi={0};bi.bmiHeader.biSize=sizeof bi.bmiHeader;bi.bmiHeader.biWidth=cw;bi.bmiHeader.biHeight=-ch;bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;
  uint32_t*px;HDC dc=CreateCompatibleDC(NULL);HBITMAP bm=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,(void**)&px,NULL,0);HGDIOBJ ob=SelectObject(dc,bm);
  HFONT f=CreateFontW(ch,cw,0,0,FW_BOLD,0,0,0,DEFAULT_CHARSET,OUT_TT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,FIXED_PITCH|FF_MODERN,L"Consolas");
  HGDIOBJ of=SelectObject(dc,f);SetTextColor(dc,0xffffff);SetBkColor(dc,0);RECT rc={0,0,cw,ch};
  for(int g=0;g<NG;g++){WCHAR c=32+g;ExtTextOutW(dc,0,0,ETO_OPAQUE|ETO_CLIPPED,&rc,&c,1,NULL);GdiFlush();
    for(int i=0;i<cw*ch;i++)cov[g*cw*ch+i]=(px[i]>>8)&255;}
  SelectObject(dc,of);SelectObject(dc,ob);DeleteObject(f);DeleteObject(bm);DeleteDC(dc);glyphs_analyze(cov,cw,ch);
}
static void layout(void){
  RECT r;GetClientRect(hw,&r);int w=r.right,h=r.bottom;if(w<16||h<16)return;
  int c=(int)(w/(float)columns+.5f);if(c<4)c=4;
  if(c!=cw){cw=c;ch=(int)(c*1.8f+.5f);make_atlas();}
  if(w!=W||h!=H){W=w;H=h;free(fb);fb=calloc((size_t)W*H,4);}
  eye_resize(&eye,(W+cw-1)/cw,(H+ch-1)/ch,cw,ch);
}
static void frame(void){
  static LARGE_INTEGER fq,last;LARGE_INTEGER n;if(!fq.QuadPart){QueryPerformanceFrequency(&fq);QueryPerformanceCounter(&last);}
  QueryPerformanceCounter(&n);float dt=(float)(n.QuadPart-last.QuadPart)/fq.QuadPart;last=n;if(!(dt>.0005f))dt=.0005f;if(dt>.05f)dt=.05f;
  if(!fb||IsIconic(hw)){Sleep(30);return;}
  POINT p;static POINT lp;if(GetCursorPos(&p))lp=p;p=lp;ScreenToClient(hw,&p);
  float cx,cy,px;eye_center(&eye,cw,ch,&cx,&cy,&px);
#ifdef TESTLOG
  {static float lt;static FILE*lf;if(!lf)lf=fopen("audio.log","w");if(an.t-lt>.1f){lt=an.t;fprintf(lf,"%.1f b%.2f m%.2f t%.2f l%.1f beats%d bangs%d per%.3f mic%.1f pup%.2f\n",an.t,ana[0].bass,ana[0].mid,ana[0].treb,ana[0].loud,ana[0].beats,ana[0].bangs,ana[0].period,ana[1].loud,an.s.pupil);fflush(lf);}}
#endif
  anim_step(&an,dt,(p.x-cx)/px,(p.y-cy)/px);
  eye_render(&eye,&an.s,an.t,par);
  Blit b={&eye,cov,cw,ch,fb,W,H};par(pass_blit,&b,eye.rows);
  BITMAPINFO bi={0};bi.bmiHeader.biSize=sizeof bi.bmiHeader;bi.bmiHeader.biWidth=W;bi.bmiHeader.biHeight=-H;bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;
  HDC dc=GetDC(hw);SetDIBitsToDevice(dc,0,0,W,H,0,0,0,H,fb,&bi,DIB_RGB_COLORS);ReleaseDC(hw,dc);
}

// ---- ajustes ----
static float iniF(const WCHAR*k,float d){WCHAR b[64];GetPrivateProfileStringW(L"ojo",k,L"",b,64,ini);if(!b[0])return d;for(WCHAR*q=b;*q;q++)if(*q==',')*q='.';float v=(float)wcstod(b,NULL);return v;}
static void iniS(const WCHAR*k,float v,int dec){WCHAR b[64];int t=(int)(v*10+.5f);if(dec)wsprintfW(b,L"%d.%d",t/10,t%10);else wsprintfW(b,L"%d",(int)v);WritePrivateProfileStringW(L"ojo",k,b,ini);}
static void save(void){iniS(L"parpadeo_min",an.bmin,1);iniS(L"parpadeo_max",an.bmax,1);iniS(L"iris",(float)an.s.iris,0);iniS(L"blanco_y_negro",(float)an.s.mono,0);iniS(L"columnas",(float)columns,0);iniS(L"siempre_encima",(float)topm,0);iniS(L"dormirse_tras",an.sleepAfter,0);iniS(L"reflejo",(float)refl,0);iniS(L"audio",(float)aLevel,0);iniS(L"microfono",(float)mic,0);}
static void load(void){
  GetModuleFileNameW(NULL,ini,MAX_PATH-8);WCHAR*q=wcsrchr(ini,'\\');wcscpy(q?q+1:ini,L"ojo.ini");
  an.bmin=clampf(iniF(L"parpadeo_min",2),.2f,600);an.bmax=clampf(iniF(L"parpadeo_max",7),an.bmin,600);
  an.s.iris=(int)clampf(iniF(L"iris",0),0,4);an.s.mono=iniF(L"blanco_y_negro",0)!=0;columns=(int)clampf(iniF(L"columnas",256),70,420);topm=iniF(L"siempre_encima",0)!=0;
  an.sleepAfter=clampf(iniF(L"dormirse_tras",60),0,36000);refl=iniF(L"reflejo",1)!=0;aLevel=(int)clampf(iniF(L"audio",2),0,3);mic=iniF(L"microfono",0)!=0;an.again=AL[aLevel];
}
static void set_top(void){SetWindowPos(hw,topm?HWND_TOPMOST:HWND_NOTOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE);}
static void toggle_full(void){
  DWORD st=GetWindowLongW(hw,GWL_STYLE);full=!full;
  if(full){MONITORINFO mi={sizeof mi};GetWindowPlacement(hw,&wp);GetMonitorInfoW(MonitorFromWindow(hw,MONITOR_DEFAULTTONEAREST),&mi);
    SetWindowLongW(hw,GWL_STYLE,st&~WS_OVERLAPPEDWINDOW);SetWindowPos(hw,HWND_TOP,mi.rcMonitor.left,mi.rcMonitor.top,mi.rcMonitor.right-mi.rcMonitor.left,mi.rcMonitor.bottom-mi.rcMonitor.top,SWP_FRAMECHANGED);}
  else{SetWindowLongW(hw,GWL_STYLE,st|WS_OVERLAPPEDWINDOW);SetWindowPlacement(hw,&wp);SetWindowPos(hw,NULL,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER|SWP_FRAMECHANGED);}
}
static const float BL[4][2]={{1,3},{2,7},{4,10},{8,20}};
static const int SL[4]={20,60,180,0};
static void command(int id){
  if(id>=10&&id<14){an.bmin=BL[id-10][0];an.bmax=BL[id-10][1];if(an.st==0)an.next=next_blink(&an);}
  else if(id>=20&&id<25)an.s.iris=id-20;
  else if(id==30)an.s.mono=!an.s.mono;
  else if(id>=40&&id<44){an.sleepAfter=(float)SL[id-40];an.idle=0;}
  else if(id==36)refl=!refl;
  else if(id>=50&&id<54){aLevel=id-50;an.again=AL[aLevel];}
  else if(id==37){static int prev=2;if(aLevel){prev=aLevel;aLevel=0;}else aLevel=prev;an.again=AL[aLevel];}
  else if(id==38)mic=!mic;
  else if(id==31){toggle_full();return;}
  else if(id==32){topm=!topm;set_top();}
  else if(id==33){DestroyWindow(hw);return;}
  else if(id==34||id==35){columns=(int)clampf(columns*(id==34?1.15f:1/1.15f),70,420);layout();}
  else return;
  save();
}
static void menu(int x,int y){
  HMENU m=CreatePopupMenu(),b=CreatePopupMenu(),c=CreatePopupMenu(),z=CreatePopupMenu(),s=CreatePopupMenu();int any=0;WCHAR t[80];
  for(int i=0;i<4;i++){int on=an.bmin==BL[i][0]&&an.bmax==BL[i][1];any|=on;wsprintfW(t,L"Entre %d y %d s",(int)BL[i][0],(int)BL[i][1]);AppendMenuW(b,on?MF_CHECKED:0,10+i,t);}
  if(!any){AppendMenuW(b,MF_CHECKED|MF_GRAYED,99,L"Personalizado (ojo.ini)");}
  const WCHAR*cn[5]={L"Avellana verdoso",L"Marr\x00f3n",L"Azul",L"Verde",L"Gris"};
  for(int i=0;i<5;i++)AppendMenuW(c,an.s.iris==i?MF_CHECKED:0,20+i,cn[i]);
  AppendMenuW(m,MF_POPUP,(UINT_PTR)b,L"Parpadeo");AppendMenuW(m,MF_POPUP,(UINT_PTR)c,L"Color del iris");
  const WCHAR*sn[4]={L"Tras 20 segundos",L"Tras 1 minuto",L"Tras 3 minutos",L"Nunca"};
  for(int i=0;i<4;i++)AppendMenuW(z,(int)an.sleepAfter==SL[i]?MF_CHECKED:0,40+i,sn[i]);
  AppendMenuW(m,MF_POPUP,(UINT_PTR)z,L"Dormirse");
  const WCHAR*an4[4]={L"Apagado\tA",L"Sutil",L"Normal",L"Fuerte"};
  for(int i=0;i<4;i++)AppendMenuW(s,aLevel==i?MF_CHECKED:0,50+i,an4[i]);
  AppendMenuW(s,MF_SEPARATOR,0,NULL);AppendMenuW(s,(mic?MF_CHECKED:0)|(aLevel?0:MF_GRAYED),38,L"Escuchar tambi\x00e9n el micr\x00f3" L"fono");
  AppendMenuW(m,MF_POPUP,(UINT_PTR)s,L"Reaccionar al sonido");
  AppendMenuW(m,refl?MF_CHECKED:0,36,L"Reflejar mi pantalla\tR");
  AppendMenuW(m,an.s.mono?MF_CHECKED:0,30,L"Blanco y negro\tB");AppendMenuW(m,MF_SEPARATOR,0,NULL);
  AppendMenuW(m,0,34,L"Letras m\x00e1s peque\x00f1" L"as\tRueda arriba");AppendMenuW(m,0,35,L"Letras m\x00e1s grandes\tRueda abajo");AppendMenuW(m,MF_SEPARATOR,0,NULL);
  AppendMenuW(m,full?MF_CHECKED:0,31,L"Pantalla completa\tF11");AppendMenuW(m,topm?MF_CHECKED:0,32,L"Siempre encima\tT");
  AppendMenuW(m,MF_SEPARATOR,0,NULL);AppendMenuW(m,0,33,L"Salir");
  int id=TrackPopupMenu(m,TPM_RETURNCMD|TPM_RIGHTBUTTON,x,y,0,hw,NULL);DestroyMenu(m);if(id)command(id);
}
static LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){
  switch(m){
  case WM_SIZE:if(hw&&w!=SIZE_MINIMIZED){layout();if(modal)frame();}return 0;
  case WM_ERASEBKGND:return 1;
  case WM_PAINT:{PAINTSTRUCT ps;BeginPaint(h,&ps);EndPaint(h,&ps);return 0;}
  case WM_GETMINMAXINFO:((MINMAXINFO*)l)->ptMinTrackSize.x=240;((MINMAXINFO*)l)->ptMinTrackSize.y=180;return 0;
  case WM_LBUTTONDOWN:SetCapture(h);anim_press(&an);return 0;
  case WM_LBUTTONUP:ReleaseCapture();anim_release(&an);return 0;
  case WM_CAPTURECHANGED:anim_release(&an);return 0;
  case WM_RBUTTONUP:{POINT p={GET_X_LPARAM(l),GET_Y_LPARAM(l)};ClientToScreen(h,&p);menu(p.x,p.y);return 0;}
  case WM_MOUSEWHEEL:command(GET_WHEEL_DELTA_WPARAM(w)>0?34:35);return 0;
  case WM_KEYDOWN:if(l&(1<<30))return 0;
    if(w==VK_F11||w=='F')command(31);else if(w=='B')command(30);else if(w=='T')command(32);else if(w=='R')command(36);else if(w=='A')command(37);
    else if(w==VK_ESCAPE){if(full)toggle_full();else DestroyWindow(h);}
    else if(w==VK_SPACE)anim_press(&an);return 0;
  case WM_KEYUP:if(w==VK_SPACE)anim_release(&an);return 0;
  case WM_ENTERSIZEMOVE:case WM_ENTERMENULOOP:modal=1;SetTimer(h,1,15,NULL);return 0;
  case WM_EXITSIZEMOVE:case WM_EXITMENULOOP:modal=0;KillTimer(h,1);return 0;
  case WM_TIMER:if(modal)frame();return 0;
  case WM_DESTROY:PostQuitMessage(0);return 0;}
  return DefWindowProcW(h,m,w,l);
}
int WINAPI WinMain(HINSTANCE hi,HINSTANCE a,LPSTR b,int show){
  SetProcessDPIAware();par_init();ojo_init();rs^=GetTickCount()|1;load();anim_init(&an);
  WNDCLASSW wc={0};wc.lpfnWndProc=proc;wc.hInstance=hi;wc.lpszClassName=L"OjoASCII";wc.hCursor=LoadCursorW(NULL,(LPCWSTR)IDC_ARROW);wc.hIcon=LoadIconW(hi,MAKEINTRESOURCEW(1));RegisterClassW(&wc);
  int sw=GetSystemMetrics(SM_CXSCREEN),sh=GetSystemMetrics(SM_CYSCREEN),w=sw*7/10,h=w*10/16;if(h>sh*8/10){h=sh*8/10;w=h*16/10;}
  HWND z=CreateWindowW(L"OjoASCII",L"Ojo",WS_OVERLAPPEDWINDOW,(sw-w)/2,(sh-h)/2,w,h,NULL,NULL,hi,NULL);hw=z;
  layout();if(topm)set_top();ShowWindow(hw,show);CreateThread(NULL,0,grab,NULL,0,NULL);
  an.src[0]=&ana[0];an.src[1]=&ana[1];for(int i=0;i<2;i++)CreateThread(NULL,0,hear_thread,(void*)(intptr_t)i,0,NULL);timeBeginPeriod(1);
  LARGE_INTEGER fq,t0,t1;QueryPerformanceFrequency(&fq);
  for(;;){MSG m;while(PeekMessageW(&m,NULL,0,0,PM_REMOVE)){if(m.message==WM_QUIT)ExitProcess(0);TranslateMessage(&m);DispatchMessageW(&m);}
    QueryPerformanceCounter(&t0);frame();DwmFlush();QueryPerformanceCounter(&t1);
    int ms=(int)((t1.QuadPart-t0.QuadPart)*1000/fq.QuadPart);if(ms<15)Sleep(15-ms);}
}
