#define UNICODE
#define COBJMACROS
#define _UNICODE
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <winhttp.h>
#include <shellapi.h>
#include <shlwapi.h>
#include <shlobj.h>
#include <objbase.h>
#include <shobjidl.h>
#include <tlhelp32.h>
#include <dwmapi.h>
#include <math.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#define GH_USER "Luxkor"
#define TOPIC "\"luxkor-app\""
#define MAXA 64
#define WM_UI (WM_APP+1)
#define SBW 236
#define HDR 64
#define FOOT 56
#define PAD 24
#define GAP 16
#define CARDH 180
#define MINCARD 300
#define S(x) MulDiv(x,dpi,96)
/* paleta (tomada de LuxkorAccountManager) */
#define K_SIDE 0x08080b
#define K_BG   0x0f0f14
#define K_PAN  0x1a1a22
#define K_PAN2 0x23232c
#define K_LINE 0x2e2e3a
#define K_INK  0xf4f4f7
#define K_MUT  0x9696a6
#define K_FNT  0x62626f
#define K_ACC  0xff3347
#define K_OK   0x3ddc97
#define K_WARN 0xffc65c
#define K_DNG  0xff6b7d
#define A_(h) ac((UINT32)(h))
#define CO(h) RGB(((h)>>16)&255,((h)>>8)&255,(h)&255)

typedef struct{char name[64];WCHAR wn[64];WCHAR dn[64];WCHAR desc[200];char tag[40];char url[512];char inst[40];volatile int busy,pct,cancel;volatile DWORD done,total;WCHAR path[MAX_PATH];int ext;double born;float dp;char cat[48];WCHAR catd[48];char pub[24];WCHAR notes[500];void*icon;int seen;int running,closeflag,silent;}App;
static App A[MAXA];
static volatile int N,loading,neterr;
static WCHAR status[160];
static HWND hw;
static int dpi=96,W,H,drag,hvi=-1,hva,hvc=-1,hvn=-1,nav,vis[MAXA],nv;
static float sy,ty,navy;
static HFONT fT,fL,fN,fS,fB,fI,fM;
static HBRUSH bBg,bSd,bLn;
static void*G;
/* ---- animacion: alfa global, tiempo y estado ---- */
static float galpha=1;
static COLORREF gbgc;
static UINT32 ac(UINT32 h){int a=(int)(galpha*255.f+.5f);if(a<0)a=0;if(a>255)a=255;return ((UINT32)a<<24)|(h&0xFFFFFFu);}
static COLORREF mixc(COLORREF a,COLORREF b,float t){
  if(t<0)t=0;if(t>1)t=1;
  return RGB((int)(GetRValue(a)+(GetRValue(b)-GetRValue(a))*t),(int)(GetGValue(a)+(GetGValue(b)-GetGValue(a))*t),(int)(GetBValue(a)+(GetBValue(b)-GetBValue(a))*t));
}
static double now(void){static double fq;LARGE_INTEGER c;if(!fq){LARGE_INTEGER f;QueryPerformanceFrequency(&f);fq=(double)f.QuadPart;}QueryPerformanceCounter(&c);return (double)c.QuadPart/fq;}
static double t_list,t_nav,sb_t,st_t,menu_t0,tlast;static int ticking;
static void kick(void);
#ifndef HUB_VER
#define HUB_VER "v1.0.0"
#endif
static char token[200],hubnew[40],hubdl[512];
static int s_autocheck=1,s_autoupd,s_lnkd,s_lnks,s_hourly,s_hubchk=1,sortm;
static WCHAR hubdir[MAX_PATH],root[MAX_PATH],ini[MAX_PATH];
static volatile int hubbusy,hubpct,hubphase;
static WCHAR hubnotes[500];static char hubpub[24],hubprompted[40];static int s_hubmode;
static int s_tray,s_runmode,s_fx,s_autostart,s_starthidden,s_notify,s_reopen=1;
static int quitting,trayon,notified;static HANDLE hmx;
static int lowq;
static int fxoff(void){return s_fx==1||(s_fx==2&&lowq);}

static void setstatus(const WCHAR*s){wcsncpy(status,s,159);status[159]=0;st_t=now();PostMessage(hw,WM_UI,0,0);}
static void W16(const char*s,WCHAR*o,int n){MultiByteToWideChar(CP_UTF8,0,s,-1,o,n);}

static __thread size_t g_len;
static int http(const char*url,HANDLE file,int idx,char**out){
  WCHAR wu[700],host[256],path[1300],ex[600];
  W16(url,wu,700);
  URL_COMPONENTS uc;memset(&uc,0,sizeof uc);uc.dwStructSize=sizeof uc;
  uc.lpszHostName=host;uc.dwHostNameLength=256;uc.lpszUrlPath=path;uc.dwUrlPathLength=600;uc.lpszExtraInfo=ex;uc.dwExtraInfoLength=600;
  if(!WinHttpCrackUrl(wu,0,0,&uc))return 0;
  wcscat(path,ex);
  HINTERNET s=WinHttpOpen(L"LuxkorHub/1.0",WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,NULL,NULL,0);
  if(!s)return 0;
  HINTERNET c=WinHttpConnect(s,host,uc.nPort,0);
  HINTERNET r=c?WinHttpOpenRequest(c,L"GET",path,NULL,WINHTTP_NO_REFERER,WINHTTP_DEFAULT_ACCEPT_TYPES,uc.nScheme==INTERNET_SCHEME_HTTPS?WINHTTP_FLAG_SECURE:0):NULL;
  int ok=0;
  if(r){
    if(!file)WinHttpAddRequestHeaders(r,L"Accept: application/vnd.github+json",(DWORD)-1,WINHTTP_ADDREQ_FLAG_ADD);
    if(token[0]&&!wcscmp(host,L"api.github.com")){WCHAR wt[220],ah[300];W16(token,wt,220);swprintf(ah,300,L"Authorization: Bearer %ls",wt);WinHttpAddRequestHeaders(r,ah,(DWORD)-1,WINHTTP_ADDREQ_FLAG_ADD);}
    if(WinHttpSendRequest(r,WINHTTP_NO_ADDITIONAL_HEADERS,0,NULL,0,0,0)&&WinHttpReceiveResponse(r,NULL)){
      DWORD code=0,sz=sizeof code;
      WinHttpQueryHeaders(r,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,NULL,&code,&sz,NULL);
      if(code==200){
        DWORD total=0;sz=sizeof total;
        WinHttpQueryHeaders(r,WINHTTP_QUERY_CONTENT_LENGTH|WINHTTP_QUERY_FLAG_NUMBER,NULL,&total,&sz,NULL);
        static __thread char buf[32768];
        size_t cap=0,len=0;char*m=NULL;DWORD n=0,done=0;BOOL rd;ok=1;
        while((rd=WinHttpReadData(r,buf,sizeof buf,&n))&&n){
          if(file&&idx>=0&&A[idx].cancel){ok=0;break;}
          if(file){DWORD w;WriteFile(file,buf,n,&w,NULL);done+=n;
            if(idx==-2&&total){hubpct=(int)(done*100.0/total);PostMessage(hw,WM_UI,0,0);}
          if(idx>=0){A[idx].done=done;A[idx].total=total;if(total){int p=(int)(done*100.0/total);if(p!=A[idx].pct){A[idx].pct=p;PostMessage(hw,WM_UI,0,0);}}}}
          else{if(len+n+1>cap){cap=(len+n+1)*2;m=realloc(m,cap);}memcpy(m+len,buf,n);len+=n;}
        }
        if(!rd)ok=0;if(file&&total&&done!=total)ok=0;
        if(!file){if(m)m[len]=0;*out=m;g_len=len;}
      }
    }
  }
  if(r)WinHttpCloseHandle(r);if(c)WinHttpCloseHandle(c);WinHttpCloseHandle(s);
  return ok;
}

static int jstr(const char*p,const char*lim,const char*key,char*out,int max){
  const char*k=strstr(p,key);if(!k||(lim&&k>=lim))return 0;
  k+=strlen(key);while(*k==' ')k++;
  if(*k!='"')return 0;k++;
  int i=0;
  while(*k&&*k!='"'&&i<max-1){
    if(*k=='\\'){k++;if(*k=='u'){k+=5;out[i++]='?';continue;}out[i++]=(*k=='n'||*k=='r'||*k=='t')?' ':*k;k++;continue;}
    out[i++]=*k++;
  }
  out[i]=0;return 1;
}

static void appdir(const char*name,WCHAR*out){
  WCHAR b[MAX_PATH],w[64];GetEnvironmentVariableW(L"LOCALAPPDATA",b,MAX_PATH);W16(name,w,64);
  swprintf(out,MAX_PATH,L"%ls\\%ls",root,w);
}
static void mkdirs(WCHAR*p){for(WCHAR*c=p+3;*c;c++)if(*c==L'\\'){*c=0;CreateDirectoryW(p,0);*c=L'\\';}CreateDirectoryW(p,0);}
static void fpath(const App*a,const WCHAR*file,WCHAR*o){WCHAR d[MAX_PATH];appdir(a->name,d);swprintf(o,MAX_PATH,L"%ls\\%ls",d,file);}

/* ruta real del exe: carpeta del hub o archivo vinculado */
static void resolve(App*a){
  WCHAR ex[80],ef[MAX_PATH],lf[MAX_PATH];a->path[0]=0;a->ext=0;
  swprintf(ex,80,L"%ls.exe",a->wn);fpath(a,ex,ef);
  if(GetFileAttributesW(ef)!=INVALID_FILE_ATTRIBUTES){wcscpy(a->path,ef);if(!a->inst[0])strcpy(a->inst,"?");return;}
  fpath(a,L"path.txt",lf);
  HANDLE h=CreateFileW(lf,GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0);
  if(h!=INVALID_HANDLE_VALUE){
    WCHAR b[MAX_PATH];DWORD r=0;ReadFile(h,b,(MAX_PATH-1)*2,&r,0);CloseHandle(h);b[r/2]=0;
    if(b[0]&&GetFileAttributesW(b)!=INVALID_FILE_ATTRIBUTES){wcscpy(a->path,b);a->ext=1;if(!a->inst[0])strcpy(a->inst,"?");return;}
  }
  a->inst[0]=0;
}
static void linkapp(int i,const WCHAR*path){
  App*a=&A[i];WCHAR d[MAX_PATH],f[MAX_PATH];DWORD w;
  appdir(a->name,d);mkdirs(d);
  fpath(a,L"path.txt",f);HANDLE h=CreateFileW(f,GENERIC_WRITE,0,0,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);
  if(h!=INVALID_HANDLE_VALUE){WriteFile(h,path,(DWORD)(wcslen(path)*2),&w,0);CloseHandle(h);}
  fpath(a,L"version.txt",f);
  if(GetFileAttributesW(f)==INVALID_FILE_ATTRIBUTES){h=CreateFileW(f,GENERIC_WRITE,0,0,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);if(h!=INVALID_HANDLE_VALUE){WriteFile(h,"?",1,&w,0);CloseHandle(h);}}
  wcscpy(a->path,path);a->ext=1;if(!a->inst[0])strcpy(a->inst,"?");
}

/* ---------- ajustes ---------- */
static void settings_load(void){
  WCHAR b[MAX_PATH],t[MAX_PATH],tk[220];
  GetEnvironmentVariableW(L"LOCALAPPDATA",b,MAX_PATH);swprintf(hubdir,MAX_PATH,L"%ls\\LuxkorHub",b);mkdirs(hubdir);
  swprintf(ini,MAX_PATH,L"%ls\\settings.ini",hubdir);
  GetPrivateProfileStringW(L"hub",L"root",L"",t,MAX_PATH,ini);
  if(t[0])wcscpy(root,t);else swprintf(root,MAX_PATH,L"%ls\\apps",hubdir);
  GetPrivateProfileStringW(L"hub",L"token",L"",tk,220,ini);WideCharToMultiByte(CP_UTF8,0,tk,-1,token,200,0,0);
  s_autocheck=GetPrivateProfileIntW(L"hub",L"autocheck",1,ini);s_autoupd=GetPrivateProfileIntW(L"hub",L"autoupd",0,ini);
  s_lnkd=GetPrivateProfileIntW(L"hub",L"lnkdesk",0,ini);s_lnks=GetPrivateProfileIntW(L"hub",L"lnkstart",0,ini);
  s_hourly=GetPrivateProfileIntW(L"hub",L"hourly",0,ini);s_hubchk=GetPrivateProfileIntW(L"hub",L"hubcheck",1,ini);
  sortm=GetPrivateProfileIntW(L"hub",L"sort",0,ini);if(sortm<0||sortm>2)sortm=0;
  s_tray=GetPrivateProfileIntW(L"hub",L"tray",0,ini);s_runmode=GetPrivateProfileIntW(L"hub",L"runmode",0,ini);if(s_runmode<0||s_runmode>2)s_runmode=0;
  s_fx=GetPrivateProfileIntW(L"hub",L"fxmode",2,ini);if(s_fx<0||s_fx>2)s_fx=2;s_autostart=GetPrivateProfileIntW(L"hub",L"autostart",0,ini);
  s_starthidden=GetPrivateProfileIntW(L"hub",L"starthidden",0,ini);s_notify=GetPrivateProfileIntW(L"hub",L"notify",1,ini);s_reopen=GetPrivateProfileIntW(L"hub",L"reopen",1,ini);s_hubmode=GetPrivateProfileIntW(L"hub",L"hubmode",0,ini);
}
static void settings_save(void){
  WCHAR t[16],tk[220];W16(token,tk,220);
  WritePrivateProfileStringW(L"hub",L"token",tk,ini);WritePrivateProfileStringW(L"hub",L"root",root,ini);
#define WI(k,v) {swprintf(t,16,L"%d",(int)(v));WritePrivateProfileStringW(L"hub",k,t,ini);}
  WI(L"autocheck",s_autocheck)WI(L"autoupd",s_autoupd)WI(L"lnkdesk",s_lnkd)WI(L"lnkstart",s_lnks)WI(L"hourly",s_hourly)WI(L"hubcheck",s_hubchk)WI(L"sort",sortm)WI(L"tray",s_tray)WI(L"runmode",s_runmode)WI(L"fxmode",s_fx)WI(L"autostart",s_autostart)WI(L"starthidden",s_starthidden)WI(L"notify",s_notify)WI(L"reopen",s_reopen)WI(L"hubmode",s_hubmode)
}

static void autostart_apply(void){
  HKEY k;if(RegOpenKeyExW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Run",0,KEY_SET_VALUE,&k)!=ERROR_SUCCESS)return;
  if(s_autostart){WCHAR self[MAX_PATH],v[MAX_PATH+24];GetModuleFileNameW(0,self,MAX_PATH);swprintf(v,MAX_PATH+24,L"\"%ls\"%ls",self,s_starthidden?L" --tray":L"");
    RegSetValueExW(k,L"LuxkorHub",0,REG_SZ,(const BYTE*)v,(DWORD)((wcslen(v)+1)*2));}
  else RegDeleteValueW(k,L"LuxkorHub");
  RegCloseKey(k);
}

/* ---------- utilidades de datos ---------- */
static int findapp(const char*nm){for(int i=0;i<N;i++)if(!strcmp(A[i].name,nm))return i;return -1;}
static void mkdisp(App*a){W16(a->name,a->wn,64);wcscpy(a->dn,a->wn);for(WCHAR*z=a->dn;*z;z++)if(*z==L'-'||*z==L'_')*z=L' ';W16(a->cat,a->catd,48);}
static void readver(App*a){
  WCHAR vf[MAX_PATH];fpath(a,L"version.txt",vf);a->inst[0]=0;
  HANDLE h=CreateFileW(vf,GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0);
  if(h!=INVALID_HANDLE_VALUE){DWORD r=0;ReadFile(h,a->inst,39,&r,0);a->inst[r]=0;CloseHandle(h);}
}
static int jtext(const char*p,const char*lim,const char*key,char*out,int max){
  const char*k=strstr(p,key);if(!k||(lim&&k>=lim))return 0;
  k+=strlen(key);while(*k==' ')k++;if(*k!='"')return 0;k++;int i=0;
  while(*k&&*k!='"'&&i<max-1){
    if(*k=='\\'){k++;if(*k=='u'){k+=5;out[i++]='?';continue;}
      if(*k=='n'){out[i++]='\n';k++;continue;}if(*k=='r'||*k=='t'){k++;continue;}out[i++]=*k++;continue;}
    if(*k=='#'||*k=='*'||*k=='`'){k++;continue;}
    out[i++]=*k++;
  }
  out[i]=0;return 1;
}

/* ---------- cache de la lista ---------- */
static void cache_save(void){
  WCHAR f[MAX_PATH];swprintf(f,MAX_PATH,L"%ls\\cache.dat",hubdir);
  HANDLE h=CreateFileW(f,GENERIC_WRITE,0,0,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);if(h==INVALID_HANDLE_VALUE)return;
  for(int i=0;i<N;i++){
    App*a=&A[i];char d[620],nt[1500],ln[3600];d[0]=nt[0]=0;
    WideCharToMultiByte(CP_UTF8,0,a->desc,-1,d,620,0,0);WideCharToMultiByte(CP_UTF8,0,a->notes,-1,nt,1500,0,0);
    for(char*c=d;*c;c++)if(*c=='\t'||*c=='\n'||*c=='\r')*c=' ';
    for(char*c=nt;*c;c++){if(*c=='\n')*c=0x1e;else if(*c=='\t'||*c=='\r')*c=' ';}
    int n=snprintf(ln,sizeof ln,"%s\t%s\t%s\t%s\t%s\t%s\t%s\n",a->name,d,a->tag,a->url,a->cat,a->pub,nt);
    if(n<0||n>=(int)sizeof ln)n=(int)sizeof ln-1;DWORD w;WriteFile(h,ln,n,&w,0);
  }
  CloseHandle(h);
}
static void cache_load(void){
  WCHAR f[MAX_PATH];swprintf(f,MAX_PATH,L"%ls\\cache.dat",hubdir);
  HANDLE h=CreateFileW(f,GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0);if(h==INVALID_HANDLE_VALUE)return;
  DWORD sz=GetFileSize(h,0);if(!sz||sz>400000){CloseHandle(h);return;}
  char*b=(char*)malloc(sz+1);DWORD r=0;ReadFile(h,b,sz,&r,0);CloseHandle(h);b[r]=0;
  char*p=b;
  while(*p&&N<MAXA){
    char*e=strchr(p,'\n');if(e)*e=0;
    char*fld[7];int nf=0;char*q=p;fld[nf++]=q;
    for(;*q&&nf<7;q++)if(*q=='\t'){*q=0;fld[nf++]=q+1;}
    if(nf==7&&fld[0][0]&&fld[2][0]&&fld[3][0]){
      App*a=&A[N];memset(a,0,sizeof *a);
      snprintf(a->name,64,"%s",fld[0]);snprintf(a->tag,40,"%s",fld[2]);snprintf(a->url,512,"%s",fld[3]);snprintf(a->cat,48,"%s",fld[4]);snprintf(a->pub,24,"%s",fld[5]);
      mkdisp(a);W16(fld[1],a->desc,200);
      for(char*c=fld[6];*c;c++)if(*c==0x1e)*c='\n';W16(fld[6],a->notes,500);
      readver(a);resolve(a);a->born=now();N++;
    }
    if(!e)break;p=e+1;
  }
  free(b);
}

/* ---------- iconos de las apps (icon.png en la raiz del repo) ---------- */
int WINAPI GdipCreateBitmapFromStream(void*,void**);
int WINAPI GdipCreateBitmapFromScan0(int,int,int,int,void*,void**);
int WINAPI GdipCreateImageAttributes(void**);
int WINAPI GdipSetImageAttributesColorMatrix(void*,int,BOOL,const void*,const void*,int);
int WINAPI GdipDrawImageRectRectI(void*,void*,int,int,int,int,int,int,int,int,int,void*,void*,void*);
int WINAPI GdipDrawImageRectI(void*,void*,int,int,int,int);
int WINAPI GdipSetCompositingQuality(void*,int);
int WINAPI GdipSetClipRectI(void*,int,int,int,int,int);
int WINAPI GdipGetImageThumbnail(void*,UINT,UINT,void**,void*,void*);
int WINAPI GdipDisposeImage(void*);
int WINAPI GdipGetImageGraphicsContext(void*,void**);
int WINAPI GdipGraphicsClear(void*,UINT32);
int WINAPI GdipSetSmoothingMode(void*,int);
int WINAPI GdipSetClipPath(void*,void*,int);
int WINAPI GdipDeleteGraphics(void*);
int WINAPI GdipDeletePath(void*);
static void*rrp(float,float,float,float,float);
static void loadicon(int i){
  App*a=&A[i];WCHAR dir[MAX_PATH],f[MAX_PATH],w[64];W16(a->name,w,64);
  swprintf(dir,MAX_PATH,L"%ls\\icons",hubdir);CreateDirectoryW(dir,0);swprintf(f,MAX_PATH,L"%ls\\%ls.png",dir,w);
  char*buf=0;size_t len=0;
  HANDLE h=CreateFileW(f,GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0);
  if(h!=INVALID_HANDLE_VALUE){DWORD sz=GetFileSize(h,0);if(sz>0&&sz<2000000){buf=(char*)malloc(sz);DWORD r=0;ReadFile(h,buf,sz,&r,0);len=r;}CloseHandle(h);}
  if(!buf){
    char u[200];snprintf(u,200,"https://raw.githubusercontent.com/Luxkor/%s/HEAD/icon.png",a->name);
    if(http(u,0,-1,&buf)&&buf&&g_len>8&&g_len<2000000){
      len=g_len;HANDLE o=CreateFileW(f,GENERIC_WRITE,0,0,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);
      if(o!=INVALID_HANDLE_VALUE){DWORD wr;WriteFile(o,buf,(DWORD)len,&wr,0);CloseHandle(o);}
    }else{free(buf);buf=0;}
  }
  if(buf&&len>8){
    void*st=SHCreateMemStream((const BYTE*)buf,(UINT)len);void*bmp=0;
    if(st&&GdipCreateBitmapFromStream(st,&bmp)==0&&bmp){
      void*th=0,*rb=0;
      if(GdipGetImageThumbnail(bmp,96,96,&th,NULL,NULL)==0&&th&&GdipCreateBitmapFromScan0(96,96,0,0x26200A,NULL,&rb)==0&&rb){
        void*g2=0;GdipGetImageGraphicsContext(rb,&g2);
        if(g2){GdipSetSmoothingMode(g2,4);GdipGraphicsClear(g2,0);void*cp=rrp(0,0,96,96,28);GdipSetClipPath(g2,cp,0);GdipDrawImageRectI(g2,th,0,0,96,96);GdipDeletePath(cp);GdipDeleteGraphics(g2);}
        GdipDisposeImage(th);GdipDisposeImage(bmp);bmp=rb;
      }else if(th){GdipDisposeImage(bmp);bmp=th;}
      A[i].icon=bmp;PostMessage(hw,WM_UI,0,0);}
  }
  free(buf);
}

/* ---------- accesos directos ---------- */
static int mklnk(const WCHAR*lnk,const WCHAR*target,const WCHAR*wd){
  IShellLinkW*sl=0;IPersistFile*pf=0;int ok=0;HRESULT h0=CoInitialize(0);
  if(SUCCEEDED(CoCreateInstance(&CLSID_ShellLink,0,CLSCTX_INPROC_SERVER,&IID_IShellLinkW,(void**)&sl))&&sl){
    IShellLinkW_SetPath(sl,target);IShellLinkW_SetWorkingDirectory(sl,wd);
    if(SUCCEEDED(IShellLinkW_QueryInterface(sl,&IID_IPersistFile,(void**)&pf))&&pf){ok=SUCCEEDED(IPersistFile_Save(pf,lnk,TRUE));IPersistFile_Release(pf);}
    IShellLinkW_Release(sl);
  }
  if(SUCCEEDED(h0))CoUninitialize();
  return ok;
}
static void lnkpath(const App*a,int where,WCHAR*o){WCHAR d[MAX_PATH];if(SHGetFolderPathW(NULL,where?0x2:0x10,NULL,0,d)!=S_OK)d[0]=0;swprintf(o,MAX_PATH,L"%ls\\%ls.lnk",d,a->dn);}
static void makelinks(const App*a){
  WCHAR l[MAX_PATH],d[MAX_PATH];if(!a->path[0])return;wcscpy(d,a->path);PathRemoveFileSpecW(d);
  if(s_lnkd){lnkpath(a,0,l);mklnk(l,a->path,d);}
  if(s_lnks){lnkpath(a,1,l);mklnk(l,a->path,d);}
}
static void dellinks(const App*a){WCHAR l[MAX_PATH];lnkpath(a,0,l);DeleteFileW(l);lnkpath(a,1,l);DeleteFileW(l);}

/* busqueda del exe en el PC */
typedef struct{int idx;WCHAR want[80];WCHAR best[MAX_PATH];int score;FILETIME bt;int visited;DWORD t0;}Scan;
static int norm(const WCHAR*s,WCHAR*o,int n){int k=0;for(;*s&&k<n-1;s++)if(iswalnum(*s))o[k++]=(WCHAR)towlower(*s);o[k]=0;return k;}
static void scandir(Scan*sc,const WCHAR*dir,int depth){
  if(depth<0||sc->visited>150000||GetTickCount()-sc->t0>25000||A[sc->idx].cancel)return;
  WCHAR pat[MAX_PATH+4];swprintf(pat,MAX_PATH+4,L"%ls\\*",dir);
  WIN32_FIND_DATAW fd;HANDLE h=FindFirstFileW(pat,&fd);if(h==INVALID_HANDLE_VALUE)return;
  do{
    sc->visited++;
    if(fd.cFileName[0]==L'.'&&(!fd.cFileName[1]||(fd.cFileName[1]==L'.'&&!fd.cFileName[2])))continue;
    WCHAR full[MAX_PATH+4];
    if(fd.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY){
      if(fd.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)continue;
      if(!_wcsicmp(fd.cFileName,L"node_modules")||!_wcsicmp(fd.cFileName,L".git")||!_wcsicmp(fd.cFileName,L"Windows")||!_wcsicmp(fd.cFileName,L"$Recycle.Bin"))continue;
      swprintf(full,MAX_PATH+4,L"%ls\\%ls",dir,fd.cFileName);scandir(sc,full,depth-1);
    }else{
      size_t L=wcslen(fd.cFileName);
      if(L>4&&!_wcsicmp(fd.cFileName+L-4,L".exe")){
        WCHAR base[MAX_PATH],nn[MAX_PATH];wcsncpy(base,fd.cFileName,L-4);base[L-4]=0;int n=norm(base,nn,MAX_PATH);
        int score=0;
        if(!wcscmp(nn,sc->want))score=3;
        else if(n>=8&&(wcsstr(sc->want,nn)||wcsstr(nn,sc->want)))score=1;
        if(score&&(score>sc->score||(score==sc->score&&CompareFileTime(&fd.ftLastWriteTime,&sc->bt)>0))){
          swprintf(full,MAX_PATH+4,L"%ls\\%ls",dir,fd.cFileName);wcsncpy(sc->best,full,MAX_PATH-1);sc->best[MAX_PATH-1]=0;
          sc->score=score;sc->bt=fd.ftLastWriteTime;
        }
      }
    }
  }while(FindNextFileW(h,&fd));
  FindClose(h);
}
static DWORD WINAPI finder(LPVOID v){
  int i=(int)(INT_PTR)v;App*a=&A[i];Scan*sc=(Scan*)calloc(1,sizeof(Scan));
  sc->idx=i;sc->t0=GetTickCount();norm(a->wn,sc->want,80);
  static const int cs[]={0x10,5};static const int dp[]={4,4};
  WCHAR r[MAX_PATH],dl[MAX_PATH+16];
  for(int k=0;k<2;k++)if(SHGetFolderPathW(NULL,cs[k],NULL,0,r)==S_OK)scandir(sc,r,dp[k]);
  if(SHGetFolderPathW(NULL,0x28,NULL,0,r)==S_OK){swprintf(dl,MAX_PATH+16,L"%ls\\Downloads",r);scandir(sc,dl,3);}
  if(GetEnvironmentVariableW(L"OneDrive",r,MAX_PATH)>0)scandir(sc,r,4);
  if(SHGetFolderPathW(NULL,0x1c,NULL,0,r)==S_OK)scandir(sc,r,4);
  if(SHGetFolderPathW(NULL,0x1a,NULL,0,r)==S_OK)scandir(sc,r,3);
  if(SHGetFolderPathW(NULL,0x26,NULL,0,r)==S_OK)scandir(sc,r,3);
  if(SHGetFolderPathW(NULL,0x2a,NULL,0,r)==S_OK)scandir(sc,r,3);
  if(SHGetFolderPathW(NULL,0x28,NULL,0,r)==S_OK)scandir(sc,r,2);
  {WCHAR dr[256];DWORD n=GetLogicalDriveStringsW(255,dr);(void)n;
   for(WCHAR*p=dr;*p;p+=wcslen(p)+1)if(GetDriveTypeW(p)==DRIVE_FIXED){WCHAR root[3]={p[0],p[1],0};scandir(sc,root,3);}}
  int found=sc->score>0,canc=a->cancel;
  if(canc)setstatus(L"Búsqueda cancelada");
  else if(found){linkapp(i,sc->best);WCHAR m[MAX_PATH+60];swprintf(m,MAX_PATH+60,L"%ls encontrada: %ls",a->dn,sc->best);setstatus(m);}
  free(sc);
  a->busy=0;a->cancel=0;PostMessage(hw,WM_UI,0,0);
  if(!found&&!canc)PostMessage(hw,WM_APP+2,(WPARAM)i,0);
  return 0;
}

static DWORD WINAPI loader(LPVOID v){
  loading=1;neterr=0;
  for(int i=0;i<N;i++)A[i].seen=0;
  char*js=0;
  if(!http("https://api.github.com/users/" GH_USER "/repos?per_page=100",0,-1,&js)||!js){
    free(js);loading=0;neterr=1;setstatus(L"No se pudo conectar con GitHub (¿sin internet o límite alcanzado?)");return 0;}
  const char*FN="\"full_name\":\"" GH_USER "/";const char*ANY="\"full_name\":\"";
  char*p=js;
  while(N<MAXA&&(p=strstr(p,FN))){
    char*nx=strstr(p+10,ANY);char*t=strstr(p,TOPIC);
    char nm[64];const char*q=p+strlen(FN);int i=0;while(*q&&*q!='"'&&i<63)nm[i++]=*q++;nm[i]=0;
    char*cur=p;p+=10;
    if(!t||(nx&&t>=nx)||!nm[0]||nm[0]=='.')continue;
    int okn=1;for(i=0;nm[i];i++)if(!(isalnum((unsigned char)nm[i])||nm[i]=='-'||nm[i]=='_'||nm[i]=='.'))okn=0;
    if(!okn)continue;
    int idx=findapp(nm),isnew=(idx<0);if(!isnew)A[idx].seen=1;
    char u[200];snprintf(u,200,"https://api.github.com/repos/" GH_USER "/%s/releases/latest",nm);
    char*rel=0;if(!http(u,0,-1,&rel)||!rel){free(rel);continue;}
    char tag[40]="",url[512]="";int ok=jstr(rel,0,"\"tag_name\":",tag,40),f=0;char*q2=rel;
    while(ok&&(q2=strstr(q2,"\"browser_download_url\":"))){
      if(jstr(q2,0,"\"browser_download_url\":",url,512)){size_t L=strlen(url);if(L>4&&!_stricmp(url+L-4,".exe")){f=1;break;}}
      q2+=10;
    }
    if(!(ok&&f)){free(rel);continue;}
    if(isnew){idx=N;memset(&A[idx],0,sizeof(App));snprintf(A[idx].name,64,"%s",nm);A[idx].born=now();}
    App*a=&A[idx];
    char d[200]="";if(jstr(cur,nx,"\"description\":",d,200))W16(d,a->desc,200);else a->desc[0]=0;
    char cat[48]="";const char*tp=strstr(cur,"\"topics\":[");
    if(tp&&(!nx||tp<nx)){tp+=10;while(*tp&&*tp!=']'){
      if(*tp=='"'){tp++;char tn[48];int k=0;while(*tp&&*tp!='"'&&k<47)tn[k++]=*tp++;tn[k]=0;if(*tp=='"')tp++;
        if(!strncmp(tn,"luxkor-",7)&&strcmp(tn,"luxkor-app")){snprintf(cat,48,"%s",tn+7);for(char*c=cat;*c;c++)if(*c=='-'||*c=='_')*c=' ';if(cat[0])cat[0]=(char)toupper((unsigned char)cat[0]);break;}
      }else tp++;}}
    snprintf(a->cat,48,"%s",cat);
    jstr(rel,0,"\"published_at\":",a->pub,24);
    char nt[1200]="";if(jtext(rel,0,"\"body\":",nt,1200)){nt[480]=0;W16(nt,a->notes,500);}else a->notes[0]=0;
    snprintf(a->tag,40,"%s",tag);snprintf(a->url,512,"%s",url);
    mkdisp(a);
    if(isnew){readver(a);resolve(a);a->seen=1;N++;}
    free(rel);PostMessage(hw,WM_UI,0,0);
  }
  free(js);
  {int anyb=0;for(int i=0;i<N;i++)if(A[i].busy)anyb=1;
   if(!anyb){int w=0;for(int i=0;i<N;i++)if(A[i].seen){if(w!=i)A[w]=A[i];w++;}N=w;}}
  cache_save();loading=0;
  setstatus(N?L"":L"No hay apps con el topic luxkor-app y un Release con .exe");
  for(int i=0;i<N;i++)if(!A[i].icon)loadicon(i);
  PostMessage(hw,WM_APP+4,0,0);
  if(s_autoupd)PostMessage(hw,WM_APP+3,0,0);
  return 0;
}

/* ---------- autoactualizacion del propio hub ---------- */
static int tagnum(const char*t){const char*d=strrchr(t,'.');return d?atoi(d+1):-1;}
static DWORD WINAPI hubcheck(LPVOID v){
  int force=(int)(INT_PTR)v;char*js=0;
  if(!http("https://api.github.com/repos/" GH_USER "/Luxkor-Hub/releases/latest",0,-1,&js)||!js){free(js);if(force)setstatus(L"No se pudo comprobar la versión del hub");return 0;}
  char tag[40]="",url[512]="";int ok=jstr(js,0,"\"tag_name\":",tag,40);char*q=js;
  while(ok&&(q=strstr(q,"\"browser_download_url\":"))){
    if(jstr(q,0,"\"browser_download_url\":",url,512)){size_t L=strlen(url);if(L>4&&!_stricmp(url+L-4,".exe"))break;url[0]=0;}
    q+=10;
  }
  int dev=!strcmp(HUB_VER,"dev");
  if(ok&&url[0]&&!dev&&tagnum(tag)>tagnum(HUB_VER)){
    snprintf(hubnew,40,"%s",tag);snprintf(hubdl,512,"%s",url);
    {char nt[1200]="";if(jtext(js,0,"\"body\":",nt,1200)){nt[480]=0;W16(nt,hubnotes,500);}else hubnotes[0]=0;hubpub[0]=0;jstr(js,0,"\"published_at\":",hubpub,24);}
    setstatus(L"Hay una versión nueva de Luxkor Hub");PostMessage(hw,WM_APP+7,(WPARAM)force,0);}
  else if(force)setstatus(dev?L"Versión de desarrollo: sin comprobación":L"Luxkor Hub está actualizado");
  free(js);PostMessage(hw,WM_UI,0,0);return 0;
}
static DWORD WINAPI hubupd(LPVOID v){
  hubbusy=1;hubpct=0;hubphase=1;PostMessage(hw,WM_UI,0,0);
  WCHAR self[MAX_PATH],nw[MAX_PATH],old[MAX_PATH];GetModuleFileNameW(0,self,MAX_PATH);
  swprintf(nw,MAX_PATH,L"%ls.new",self);swprintf(old,MAX_PATH,L"%ls.old",self);
  HANDLE f=CreateFileW(nw,GENERIC_WRITE,0,0,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);int ok=0;
  if(f!=INVALID_HANDLE_VALUE){ok=http(hubdl,f,-2,NULL);CloseHandle(f);}
  if(ok){char mz[2]={0,0};DWORD r=0;HANDLE h=CreateFileW(nw,GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0);
    if(h!=INVALID_HANDLE_VALUE){ReadFile(h,mz,2,&r,0);CloseHandle(h);}if(r!=2||mz[0]!='M'||mz[1]!='Z')ok=0;}
  if(ok){hubphase=2;DeleteFileW(old);
    if(MoveFileW(self,old)){if(MoveFileW(nw,self)){hubbusy=0;quitting=1;if(hmx){ReleaseMutex(hmx);CloseHandle(hmx);hmx=0;}ShellExecuteW(0,L"open",self,NULL,NULL,SW_SHOWNORMAL);PostMessage(hw,WM_CLOSE,0,0);return 0;}MoveFileW(old,self);}
    ok=0;}
  DeleteFileW(nw);hubbusy=0;hubphase=0;setstatus(L"No se pudo actualizar el hub (¿sin permisos en su carpeta?)");PostMessage(hw,WM_UI,0,0);return 0;
}

/* ---------- apps en ejecucion ---------- */
static UINT32 fnvw(const WCHAR*s){UINT32 h=2166136261u;for(;*s;s++){h^=(UINT32)towlower(*s);h*=16777619u;}return h;}
static int findprocs(const App*a,DWORD*pids,int max){
  if(!a->path[0])return 0;
  UINT32 want=fnvw(PathFindFileNameW(a->path));
  HANDLE snap=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);if(snap==INVALID_HANDLE_VALUE)return 0;
  PROCESSENTRY32W pe;pe.dwSize=sizeof pe;int n=0;
  if(Process32FirstW(snap,&pe))do{
    if(fnvw(pe.szExeFile)==want&&n<max){
      HANDLE h=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pe.th32ProcessID);
      if(h){WCHAR p[MAX_PATH];DWORD sz=MAX_PATH;if(QueryFullProcessImageNameW(h,0,p,&sz)&&!_wcsicmp(p,a->path))pids[n++]=pe.th32ProcessID;CloseHandle(h);}
    }
  }while(Process32NextW(snap,&pe));
  CloseHandle(snap);return n;
}
static void refresh_running(void){
  static DWORD pid[2048];static UINT32 hs[2048];int n=0,ch=0;
  HANDLE snap=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);if(snap==INVALID_HANDLE_VALUE)return;
  PROCESSENTRY32W pe;pe.dwSize=sizeof pe;
  if(Process32FirstW(snap,&pe))do{if(n<2048){pid[n]=pe.th32ProcessID;hs[n]=fnvw(pe.szExeFile);n++;}}while(Process32NextW(snap,&pe));
  CloseHandle(snap);
  for(int i=0;i<N;i++){
    App*a=&A[i];int r=0;
    if(a->inst[0]&&a->path[0]){
      UINT32 h=fnvw(PathFindFileNameW(a->path));
      for(int k=0;k<n&&!r;k++)if(hs[k]==h){
        HANDLE ph=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid[k]);
        if(ph){WCHAR p[MAX_PATH];DWORD sz=MAX_PATH;if(QueryFullProcessImageNameW(ph,0,p,&sz)&&!_wcsicmp(p,a->path))r=1;CloseHandle(ph);}
      }
    }
    if(r!=a->running){a->running=r;ch=1;}
  }
  if(ch)InvalidateRect(hw,0,FALSE);
}
static BOOL CALLBACK enumwin(HWND w,LPARAM l){
  DWORD pid=0;GetWindowThreadProcessId(w,&pid);DWORD*p=(DWORD*)l;
  for(int i=1;i<=(int)p[0];i++)if(p[i]==pid){PostMessageW(w,WM_CLOSE,0,0);break;}
  return TRUE;
}
static int alive(DWORD pid){HANDLE h=OpenProcess(SYNCHRONIZE,FALSE,pid);if(!h)return 0;int r=WaitForSingleObject(h,0)==WAIT_TIMEOUT;CloseHandle(h);return r;}
static int closeprocs(DWORD*pids,int np,int idx){
  DWORD l[20];l[0]=np;for(int i=0;i<np;i++)l[i+1]=pids[i];
  EnumWindows(enumwin,(LPARAM)l);
  for(int t=0;t<50;t++){int al=0;for(int i=0;i<np;i++)if(alive(pids[i]))al=1;if(!al)return 1;Sleep(100);}
  if((int)SendMessageW(hw,WM_APP+6,(WPARAM)idx,0)==1){
    for(int i=0;i<np;i++){HANDLE h=OpenProcess(PROCESS_TERMINATE|SYNCHRONIZE,FALSE,pids[i]);if(h){TerminateProcess(h,1);WaitForSingleObject(h,2000);CloseHandle(h);}}
    return 1;
  }
  return 0;
}
static DWORD WINAPI closer(LPVOID v){
  int i=(int)(INT_PTR)v;App*a=&A[i];DWORD pids[16];int np=findprocs(a,pids,16);
  if(np>0){if(closeprocs(pids,np,i)){a->running=0;WCHAR m[160];swprintf(m,160,L"%ls cerrada correctamente",a->dn);setstatus(m);}else setstatus(L"No se pudo cerrar la app");}
  PostMessage(hw,WM_UI,0,0);return 0;
}

static DWORD WINAPI installer(LPVOID v){
  int i=(int)(INT_PTR)v;App*a=&A[i];WCHAR d[MAX_PATH],t[MAX_PATH],e[MAX_PATH],o[MAX_PATH],vf[MAX_PATH],ex[80],msg[160];
  appdir(a->name,d);mkdirs(d);a->done=a->total=0;
  fpath(a,L"tmp.part",t);if(a->ext)wcscpy(e,a->path);else{swprintf(ex,80,L"%ls.exe",a->wn);fpath(a,ex,e);}swprintf(o,MAX_PATH,L"%ls.old",e);fpath(a,L"version.txt",vf);
  DeleteFileW(o);
  HANDLE f=CreateFileW(t,GENERIC_WRITE,0,0,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);
  int ok=0;if(f!=INVALID_HANDLE_VALUE){ok=http(a->url,f,i,NULL);CloseHandle(f);}
  const WCHAR*err=NULL;
  if(a->cancel)err=L"Descarga cancelada";
  else if(!ok)err=L"Error de descarga: revisa tu conexión";
  else{
    char mz[2]={0,0};DWORD r=0;HANDLE h=CreateFileW(t,GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0);
    if(h!=INVALID_HANDLE_VALUE){ReadFile(h,mz,2,&r,0);CloseHandle(h);}
    if(r!=2||mz[0]!='M'||mz[1]!='Z')err=L"El archivo descargado no es un .exe válido";
  }
  int closed=0;
  if(!err){
    DWORD pids[16];int np=findprocs(a,pids,16);
    if(np>0){
      int act;
      if(a->closeflag||s_runmode==1)act=1;
      else if(s_runmode==2||a->silent)act=0;
      else act=(int)SendMessageW(hw,WM_APP+5,(WPARAM)i,0);
      if(act==-1)err=L"Actualización cancelada";
      else if(act==1){if(closeprocs(pids,np,i))closed=1;else err=L"No se pudo cerrar la app";}
    }
  }
  if(!err){
    int mv=MoveFileExW(t,e,MOVEFILE_REPLACE_EXISTING|MOVEFILE_COPY_ALLOWED);
    if(!mv&&MoveFileW(e,o)){mv=MoveFileExW(t,e,MOVEFILE_COPY_ALLOWED);if(!mv)MoveFileW(o,e);}
    if(!mv)err=L"No se pudo reemplazar el archivo";
  }
  if(err){DeleteFileW(t);setstatus(err);}
  else{
    HANDLE h=CreateFileW(vf,GENERIC_WRITE,0,0,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,0);
    DWORD w;if(h!=INVALID_HANDLE_VALUE){WriteFile(h,a->tag,(DWORD)strlen(a->tag),&w,0);CloseHandle(h);}
    int was=a->inst[0];strcpy(a->inst,a->tag);if(!a->ext)wcscpy(a->path,e);if(s_lnkd||s_lnks)makelinks(a);
    swprintf(msg,160,L"%ls %ls correctamente",a->dn,was?L"actualizada":L"instalada");setstatus(msg);
    if(closed&&s_reopen)ShellExecuteW(0,L"open",a->path,NULL,NULL,SW_SHOWNORMAL);
  }
  a->busy=0;a->cancel=0;a->closeflag=0;a->silent=0;PostMessage(hw,WM_UI,0,0);return 0;
}

/* ---------- GDI+ (API plana, sin cabeceras C++) ---------- */
typedef void*GP;
typedef struct{UINT32 v;void*cb;BOOL a,b;}GSI;
typedef struct{int x,y,w,h;}GRI;
int WINAPI GdiplusStartup(ULONG_PTR*,const GSI*,void*);
int WINAPI GdipCreateFromHDC(HDC,GP*);
int WINAPI GdipDeleteGraphics(GP);
int WINAPI GdipSetSmoothingMode(GP,int);
int WINAPI GdipFlush(GP,int);
int WINAPI GdipCreateSolidFill(UINT32,GP*);
int WINAPI GdipDeleteBrush(GP);
int WINAPI GdipCreatePath(int,GP*);
int WINAPI GdipDeletePath(GP);
int WINAPI GdipAddPathArc(GP,float,float,float,float,float,float);
int WINAPI GdipClosePathFigure(GP);
int WINAPI GdipFillPath(GP,GP,GP);
int WINAPI GdipDrawPath(GP,GP,GP);
int WINAPI GdipCreatePen1(UINT32,float,int,GP*);
int WINAPI GdipDeletePen(GP);
int WINAPI GdipFillEllipse(GP,GP,float,float,float,float);
int WINAPI GdipDrawLine(GP,GP,float,float,float,float);
int WINAPI GdipCreateBitmapFromStream(void*,GP*);
int WINAPI GdipDrawImageRectI(GP,GP,int,int,int,int);
int WINAPI GdipSetInterpolationMode(GP,int);
int WINAPI GdipDrawEllipse(GP,GP,float,float,float,float);
int WINAPI GdipDrawArc(GP,GP,float,float,float,float,float,float);
int WINAPI GdipSetPenStartCap(GP,int);
int WINAPI GdipSetPenEndCap(GP,int);
int WINAPI GdipAddPathEllipse(GP,float,float,float,float);
int WINAPI GdipCreatePathGradientFromPath(GP,GP*);
int WINAPI GdipSetPathGradientCenterColor(GP,UINT32);
int WINAPI GdipSetPathGradientSurroundColorsWithCount(GP,const UINT32*,int*);
int WINAPI GdipSetClipPath(GP,GP,int);
int WINAPI GdipResetClip(GP);
int WINAPI GdipFillPolygonI(GP,GP,const POINT*,int,int);
int WINAPI GdipFillRectangleI(GP,GP,int,int,int,int);
static GP logo;
static void loadlogo(HINSTANCE hi){
  HRSRC r=FindResourceW(hi,MAKEINTRESOURCEW(2),RT_RCDATA);if(!r)return;
  void*p=LockResource(LoadResource(hi,r));DWORD n=SizeofResource(hi,r);
  void*st=SHCreateMemStream((const BYTE*)p,n);if(st)GdipCreateBitmapFromStream(st,&logo);
}
int WINAPI GdipCreateLineBrushFromRectI(const GRI*,UINT32,UINT32,int,int,GP*);

static GP rrp(float x,float y,float w,float h,float r){
  GP p;if(r*2>h)r=h/2;if(r*2>w)r=w/2;float d=r*2;GdipCreatePath(0,&p);
  GdipAddPathArc(p,x,y,d,d,180,90);GdipAddPathArc(p,x+w-d,y,d,d,270,90);
  GdipAddPathArc(p,x+w-d,y+h-d,d,d,0,90);GdipAddPathArc(p,x,y+h-d,d,d,90,90);
  GdipClosePathFigure(p);return p;
}
static void box(RECT r,int rad,UINT32 fill,UINT32 line){
  GP b,pn,p=rrp(r.left+.5f,r.top+.5f,(float)(r.right-r.left-1),(float)(r.bottom-r.top-1),(float)rad);
  if(fill){GdipCreateSolidFill(A_(fill),&b);GdipFillPath(G,b,p);GdipDeleteBrush(b);}
  if(line){GdipCreatePen1(A_(line),1,2,&pn);GdipDrawPath(G,pn,p);GdipDeletePen(pn);}
  GdipDeletePath(p);
}
static void gbox(RECT r,int rad,UINT32 c1,UINT32 c2){
  GRI g={r.left,r.top,r.right-r.left,r.bottom-r.top};GP b,p;
  if(g.w<2||g.h<2)return;
  p=rrp((float)r.left,(float)r.top,(float)g.w,(float)g.h,(float)rad);
  GdipCreateLineBrushFromRectI(&g,A_(c1),A_(c2),1,0,&b);GdipFillPath(G,b,p);GdipDeleteBrush(b);GdipDeletePath(p);
}
static void dotc(float x,float y,float d,UINT32 c){GP b;GdipCreateSolidFill(A_(c),&b);GdipFillEllipse(G,b,x,y,d,d);GdipDeleteBrush(b);}
static void T(HDC dc,HFONT f,COLORREF c,const WCHAR*s,int x,int y,int w,int h,UINT fl){
  RECT r={x,y,x+w,y+h};GdipFlush(G,1);SelectObject(dc,f);SetTextColor(dc,galpha<0.999f?mixc(gbgc,c,galpha):c);
  DrawTextW(dc,s,-1,&r,fl|DT_NOPREFIX|DT_SINGLELINE|DT_END_ELLIPSIS);
}

/* ---------- datos de la vista ---------- */
#define NAV_SET 90
#define TB 56
static WCHAR qb[128],tkb[200];static int qn,tn,focus,caret=1;
static int ncat;static WCHAR cats[8][48];
static int modal=-1;static double modal_t0;
static int isupd(const App*a){return a->inst[0]&&strcmp(a->inst,a->tag);}
static int cnt(int m){int n=0;for(int i=0;i<N;i++)if(m==0||(m==1&&A[i].inst[0])||(m==2&&isupd(&A[i])))n++;return n;}
static int cntcat(int c){int n=0;for(int i=0;i<N;i++)if(!_wcsicmp(A[i].catd,cats[c]))n++;return n;}
static int hasq(const App*a){
  if(!qn)return 1;WCHAR h[520],n[128];swprintf(h,520,L"%ls %ls %ls",a->dn,a->desc,a->catd);
  for(WCHAR*c=h;*c;c++)*c=(WCHAR)towlower(*c);wcscpy(n,qb);for(WCHAR*c=n;*c;c++)*c=(WCHAR)towlower(*c);
  return wcsstr(h,n)!=NULL;
}
static int cmp_sort(const void*x,const void*y){
  const App*a=&A[*(const int*)x],*b=&A[*(const int*)y];
  if(sortm==1){int c=strcmp(b->pub,a->pub);if(c)return c;}
  else if(sortm==2){int ra=isupd(a)?0:a->inst[0]?1:2,rb=isupd(b)?0:b->inst[0]?1:2;if(ra!=rb)return ra-rb;}
  return _wcsicmp(a->dn,b->dn);
}
static void rebuild(void){
  ncat=0;
  for(int i=0;i<N;i++){const WCHAR*c=A[i].catd;if(!c[0])continue;int f=0;for(int k=0;k<ncat;k++)if(!_wcsicmp(cats[k],c))f=1;if(!f&&ncat<8){wcsncpy(cats[ncat],c,47);cats[ncat][47]=0;ncat++;}}
  for(int i=0;i<ncat;i++)for(int j=i+1;j<ncat;j++)if(_wcsicmp(cats[j],cats[i])<0){WCHAR t[48];wcscpy(t,cats[i]);wcscpy(cats[i],cats[j]);wcscpy(cats[j],t);}
  if(nav>=3&&nav!=NAV_SET&&nav-3>=ncat)nav=0;
  nv=0;
  if(nav!=NAV_SET){
    for(int i=0;i<N;i++){const App*a=&A[i];
      int ok=nav==0||(nav==1&&a->inst[0])||(nav==2&&isupd(a))||(nav>=3&&!_wcsicmp(a->catd,cats[nav-3]));
      if(ok&&hasq(a))vis[nv++]=i;}
    qsort(vis,nv,sizeof(int),cmp_sort);
  }
}
static const WCHAR*NAVL[3]={L"Aplicaciones",L"Instaladas",L"Actualizaciones"};
static const WCHAR*NAVS[3]={L"Instala y actualiza tus apps sin pasar por GitHub",L"Apps instaladas en este equipo",L"Apps con una versión nueva disponible"};
static const WCHAR*SORTL[3]={L"Orden: A-Z",L"Orden: Recientes",L"Orden: Estado"};
static const WCHAR*navtitle(void){return nav<3?NAVL[nav]:nav==NAV_SET?L"Ajustes":cats[nav-3];}
static const WCHAR*navsub(void){return nav<3?NAVS[nav]:nav==NAV_SET?L"Token de GitHub, actualizaciones, accesos directos y carpeta de instalación":L"Apps de esta categoría";}
static int ctop(void){return S(HDR)+(nav==NAV_SET?0:S(TB));}

/* ---- ajustes: filas ---- */
typedef struct{int type,id;const WCHAR*t,*d,*o1,*o2,*o3;}SR;
static const SR SRows[]={
  {0,0,L"General",0},
  {5,7,L"Al cerrar la ventana",L"Elige qué pasa al pulsar la X de la ventana.",L"Salir",L"Seguir en la bandeja",0},
  {1,10,L"Iniciar con Windows",L"Abre el hub automáticamente al iniciar sesión."},
  {1,11,L"Iniciar minimizado en la bandeja",L"Requiere \"Seguir en la bandeja\". No abre la ventana al arrancar."},
  {1,12,L"Avisos de Windows",L"Muestra una notificación cuando hay actualizaciones y la ventana está oculta."},
  {5,9,L"Efectos visuales",L"Automático reduce los efectos si el equipo va lento. Reducidos ahorra CPU y batería.",L"Completos",L"Reducidos",L"Automático"},
  {0,0,L"Conexión con GitHub",0},
  {2,0,L"Token de GitHub",L"Opcional. Sin token GitHub limita a 60 consultas por hora; con token son 5.000 y puedes usar repos privados."},
  {0,0,L"Actualizaciones",0},
  {1,1,L"Buscar apps al abrir",L"Comprueba las versiones nuevas cada vez que inicias el hub."},
  {1,2,L"Comprobar cada hora",L"Revisa en segundo plano mientras el hub está abierto."},
  {1,3,L"Actualizar apps automáticamente",L"Instala las actualizaciones en cuanto se detectan."},
  {1,4,L"Avisar de versiones nuevas del hub",L"Comprueba si hay una versión nueva de Luxkor Hub."},
  {5,14,L"Al encontrar una versión nueva del hub",L"Preguntar abre una ventana con las novedades; Solo avisar muestra el aviso en la barra lateral.",L"Preguntar",L"Solo avisar",0},
  {5,8,L"Si la app está abierta al actualizarla",L"Qué hacer cuando una app está en ejecución.",L"Preguntar",L"Cerrarla",L"No cerrarla"},
  {1,13,L"Reabrir la app tras actualizarla",L"Si la cerró el hub, se vuelve a abrir al terminar."},
  {0,0,L"Accesos directos",0},
  {1,5,L"Acceso directo en el Escritorio",L"Se crea al instalar una app."},
  {1,6,L"Acceso directo en el menú Inicio",L"Se crea al instalar una app."},
  {0,0,L"Almacenamiento",0},
  {3,0,L"Carpeta de instalación",0},
  {0,0,L"Acerca de",0},
  {4,0,L"Luxkor Hub",0}
};
#define NSR ((int)(sizeof SRows/sizeof SRows[0]))
static float tga[16];
static const int TGIDS[]={1,2,3,4,5,6,10,11,12,13};
static int*tgp(int id){switch(id){case 1:return &s_autocheck;case 2:return &s_hourly;case 3:return &s_autoupd;case 4:return &s_hubchk;case 5:return &s_lnkd;case 10:return &s_autostart;case 11:return &s_starthidden;case 12:return &s_notify;case 13:return &s_reopen;default:return &s_lnks;}}
static int*segp(int id){switch(id){case 14:return &s_hubmode;case 7:return &s_tray;case 8:return &s_runmode;default:return &s_fx;}}
static int srh(int type){return type==0?S(46):type==1?S(66):type==2?S(136):type==5?S(116):S(98);}
static int srg(int type){return type==0?0:S(10);}
static int setw(void){int w=W-S(SBW)-2*S(PAD);return w>S(760)?S(760):w;}
static RECT setrow(int k){
  int y=S(HDR)+S(PAD)-(int)sy;for(int j=0;j<k;j++)y+=srh(SRows[j].type)+srg(SRows[j].type);
  RECT r;r.left=S(SBW)+S(PAD);r.right=r.left+setw();r.top=y;r.bottom=y+srh(SRows[k].type);return r;
}
static RECT setin(int k){RECT r=setrow(k);RECT i={r.left+S(20),r.bottom-S(20)-S(42),r.right-S(20),r.bottom-S(20)};return i;}
static RECT setsw(int k){RECT r=setrow(k);RECT w={r.right-S(20)-S(48),r.top+(r.bottom-r.top-S(26))/2,r.right-S(20),r.top+(r.bottom-r.top-S(26))/2+S(26)};return w;}
static RECT setbtn(int k,int j){
  RECT r=setrow(k);int w0=SRows[k].type==3?S(110):S(210),w1=SRows[k].type==3?S(120):S(130);
  int y=r.bottom-S(20)-S(38);RECT b;b.top=y;b.bottom=y+S(38);
  if(j==0){b.left=r.left+S(20);b.right=b.left+w0;}else{b.left=r.left+S(20)+w0+S(10);b.right=b.left+w1;}
  return b;
}
static RECT setseg(int k,int j){RECT r=setrow(k);RECT b;b.left=r.left+S(20)+j*(S(168)+S(8));b.right=b.left+S(168);b.bottom=r.bottom-S(20);b.top=b.bottom-S(38);return b;}
static int sethit(int x,int y,int*act){
  POINT p={x,y};
  for(int k=0;k<NSR;k++){
    const SR*r=&SRows[k];if(r->type==0)continue;RECT rc=setrow(k);if(!PtInRect(&rc,p))continue;
    if(r->type==1){*act=30;return -100-k;}
    if(r->type==2){RECT in=setin(k);if(PtInRect(&in,p)){*act=31;return -100-k;}return -1;}
    if(r->type==5){for(int j=0;j<3;j++){const WCHAR*o=j==0?r->o1:j==1?r->o2:r->o3;if(!o)continue;RECT b=setseg(k,j);if(PtInRect(&b,p)){*act=50+j;return -100-k;}}return -1;}
    for(int j=0;j<2;j++){RECT b=setbtn(k,j);if(PtInRect(&b,p)){*act=(r->type==3?32:34)+j;return -100-k;}}
    return -1;
  }
  return -1;
}

static int cols(void){int w=W-S(SBW)-2*S(PAD);int c=(w+S(GAP))/(S(MINCARD)+S(GAP));return c<1?1:c;}
static int cardw(void){int c=cols();return (W-S(SBW)-2*S(PAD)-(c-1)*S(GAP))/c;}
static RECT cardrc(int k){
  int c=cols(),cw=cardw(),row=k/c,col=k%c;RECT r;
  r.left=S(SBW)+S(PAD)+col*(cw+S(GAP));r.top=ctop()+S(PAD)+row*(S(CARDH)+S(GAP))-(int)sy;
  r.right=r.left+cw;r.bottom=r.top+S(CARDH);return r;
}
static int content_h(void){
  if(nav==NAV_SET){int y=S(PAD)*2;for(int k=0;k<NSR;k++)y+=srh(SRows[k].type)+srg(SRows[k].type);return y;}
  int c=cols();return S(PAD)+((nv+c-1)/c)*(S(CARDH)+S(GAP));
}
static int view_h(void){return H-ctop()-S(FOOT);}
static float maxs(void){float m=(float)(content_h()-view_h());return m>0?m:0;}
static void clampy(void){float m=maxs();if(ty<0)ty=0;if(ty>m)ty=m;if(sy<0)sy=0;if(sy>m)sy=m;}
static int thumbh(void){int vh=view_h(),c=content_h();int t=(int)((float)vh*vh/c);return t<S(40)?S(40):t;}
static RECT refr(void){RECT r;r.right=W-S(PAD);r.left=r.right-S(132);r.top=(S(HDR)-S(34))/2;r.bottom=r.top+S(34);return r;}
static RECT footbtn(void){RECT r;r.right=W-S(PAD);r.left=r.right-S(200);r.top=H-S(FOOT)+(S(FOOT)-S(36))/2;r.bottom=r.top+S(36);return r;}
static RECT sortrc(void){RECT r;r.right=W-S(PAD);r.left=r.right-S(170);r.top=S(HDR)+S(8);r.bottom=r.top+S(40);return r;}
static RECT searchrc(void){RECT s2=sortrc(),r;r.left=S(SBW)+S(PAD);r.right=s2.left-S(12);r.top=s2.top;r.bottom=s2.bottom;return r;}
static RECT clearrc(void){RECT s2=searchrc();RECT r={s2.right-S(36),s2.top+S(7),s2.right-S(8),s2.bottom-S(7)};return r;}

/* ---- barra lateral: elementos ---- */
static RECT navitem(int id){
  RECT r;r.left=S(12);r.right=S(SBW)-S(12);
  if(id<3){r.top=S(100)+id*S(46);r.bottom=r.top+S(40);}
  else if(id==NAV_SET){r.bottom=H-S(68)-S(10);r.top=r.bottom-S(40);}
  else{r.top=S(100)+3*S(46)+S(34)+(id-3)*S(40);r.bottom=r.top+S(36);}
  return r;
}
static RECT hubrc(void){RECT s2=navitem(NAV_SET);RECT r={S(12),s2.top-S(8)-S(78),S(SBW)-S(12),s2.top-S(8)};return r;}
static RECT hubbtn(void){RECT h2=hubrc();RECT r={h2.left+S(12),h2.bottom-S(12)-S(30),h2.right-S(12),h2.bottom-S(12)};return r;}
static int catvis(void){
  RECT s2=navitem(NAV_SET);int base=S(100)+3*S(46)+S(34),lim=s2.top-S(8)-(hubnew[0]?S(86):0);
  int n=(lim-base)/S(40);if(n<0)n=0;return n<ncat?n:ncat;
}
static int navhit(int x,int y){
  POINT p={x,y};
  for(int k=0;k<3;k++){RECT r=navitem(k);if(PtInRect(&r,p))return k;}
  for(int c=0;c<catvis();c++){RECT r=navitem(3+c);if(PtInRect(&r,p))return 3+c;}
  {RECT r=navitem(NAV_SET);if(PtInRect(&r,p))return NAV_SET;}
  return -1;
}

static int fw(int act){return act==3?S(76):S(40);}
static int btns(int i,RECT c,int*a,RECT*r){
  App*p=&A[i];int n=0;
  if(p->busy){a[0]=5;r[0].right=c.right-S(16);r[0].left=r[0].right-S(40);r[0].top=c.bottom-S(52);r[0].bottom=r[0].top+S(36);return 1;}
  if(!p->inst[0]){a[n++]=1;}
  else if(p->running){a[n++]=isupd(p)?17:16;}
  else{if(isupd(p))a[n++]=1;a[n++]=3;}
  a[n++]=12;
  int x0=c.left+S(16),x1=c.right-S(16),g=S(8),fixed=0,y=c.bottom-S(16)-S(36);
  for(int k=1;k<n;k++)fixed+=fw(a[k])+g;
  int x=x0;
  for(int k=0;k<n;k++){
    int w=k==0?(x1-x0)-fixed:fw(a[k]);
    r[k].left=x;r[k].right=x+w;r[k].top=y;r[k].bottom=y+S(36);x+=w+g;
  }
  return n;
}
static int hit(int x,int y,int*act){
  POINT pt={x,y};*act=0;
  {RECT r=refr();if(PtInRect(&r,pt)){*act=9;return -2;}}
  {RECT r=footbtn();if(PtInRect(&r,pt)){*act=8;return -3;}}
  if(hubnew[0]&&!hubbusy){RECT r=hubbtn();if(PtInRect(&r,pt)){*act=40;return -7;}}
  if(nav==NAV_SET){
    if(x>=S(SBW)&&y>=S(HDR)&&y<H-S(FOOT)){int r=sethit(x,y,act);if(r!=-1)return r;}
    return -1;
  }
  if(x>=S(SBW)&&y>=S(HDR)&&y<S(HDR)+S(TB)){
    if(qn){RECT r=clearrc();if(PtInRect(&r,pt)){*act=22;return -6;}}
    {RECT r=sortrc();if(PtInRect(&r,pt)){*act=21;return -5;}}
    {RECT r=searchrc();if(PtInRect(&r,pt)){*act=20;return -4;}}
    return -1;
  }
  if(x>=S(SBW)&&y>=ctop()&&y<H-S(FOOT))
    for(int k=0;k<nv;k++){int i=vis[k],a[4];RECT r[4],c=cardrc(k);int n=btns(i,c,a,r);
      for(int j=0;j<n;j++)if(PtInRect(&r[j],pt)){*act=a[j];return i;}}
  return -1;
}
static int menui=-1,mn,mact[8],mhv=-1;static RECT manc;
static void menuclose(void){menui=-1;mhv=-1;}
static const WCHAR*mlabel(int i,int act){
  switch(act){case 6:return L"Buscar en este equipo";case 7:return L"Abrir ubicación del archivo";case 15:return L"Reinstalar (reemplazar la versión descargada)";case 13:return L"Crear acceso directo en el Escritorio";case 14:return L"Ver novedades de esta versión";case 11:return L"Abrir en GitHub";
    case 4:return A[i].ext?L"Desinstalar o quitar del hub":L"Desinstalar";}
  return L"";
}
static int msep(void){return (mn>1&&mact[mn-1]==4)?mn-1:-1;}
static int moff(int k){int sp=msep();return S(6)+k*S(34)+((sp>=0&&k>=sp)?S(9):0);}
static RECT menurc(void){
  int w=S(310),h=S(12)+mn*S(34)+(msep()>=0?S(9):0);RECT m;
  m.right=manc.right;m.left=m.right-w;if(m.left<S(SBW)+S(8)){m.left=S(SBW)+S(8);m.right=m.left+w;}
  m.top=manc.bottom+S(6);if(m.top+h>H-S(FOOT)-S(4))m.top=manc.top-S(6)-h;m.bottom=m.top+h;return m;
}
static int menuhit(int x,int y){
  POINT p={x,y};RECT m=menurc();
  for(int k=0;k<mn;k++){RECT it={m.left+S(6),m.top+moff(k),m.right-S(6),m.top+moff(k)+S(34)};if(PtInRect(&it,p))return k;}
  return -1;
}
static void menu_open(int i){
  if(menui==i){menuclose();return;}
  int k=-1,f=0;for(int q=0;q<nv;q++)if(vis[q]==i)k=q;if(k<0)return;
  RECT c=cardrc(k);int a[4];RECT r[4];int n=btns(i,c,a,r);
  for(int j=0;j<n;j++)if(a[j]==12){manc=r[j];f=1;}
  if(!f)return;
  mn=0;mact[mn++]=A[i].inst[0]?7:6;if(A[i].notes[0])mact[mn++]=14;if(A[i].inst[0])mact[mn++]=13;if(A[i].inst[0])mact[mn++]=15;mact[mn++]=11;if(A[i].inst[0])mact[mn++]=4;
  menui=i;mhv=-1;menu_t0=now();kick();
}
static void wipe(App*p){
  WCHAR d[MAX_PATH],f[MAX_PATH];appdir(p->name,d);
  fpath(p,L"version.txt",f);DeleteFileW(f);fpath(p,L"tmp.part",f);DeleteFileW(f);fpath(p,L"path.txt",f);DeleteFileW(f);
  RemoveDirectoryW(d);p->inst[0]=0;p->path[0]=0;p->ext=0;
}
static void doact(int i,int a){
  App*p=&A[i];WCHAR f[MAX_PATH+8],d[MAX_PATH],q[400];
  if(a==1){if(p->busy)return;p->busy=1;p->pct=0;p->cancel=0;CreateThread(0,0,installer,(LPVOID)(INT_PTR)i,0,0);}
  else if(a==5){p->cancel=1;}
  else if(a==12){menu_open(i);}
  else if(a==15){
    if(!p->inst[0]||p->busy)return;
    swprintf(q,400,L"Se volverá a descargar %ls y se reemplazará la versión instalada.\n¿Continuar?",p->dn);
    if(MessageBoxW(hw,q,L"Luxkor Hub",MB_YESNO|MB_ICONQUESTION)==IDYES)doact(i,1);}
  else if(a==16){CreateThread(0,0,closer,(LPVOID)(INT_PTR)i,0,0);}
  else if(a==17){p->closeflag=1;doact(i,1);}
  else if(a==14){modal=i;modal_t0=now();menuclose();kick();}
  else if(a==13){if(!p->path[0])return;WCHAR l2[MAX_PATH];wcscpy(d,p->path);PathRemoveFileSpecW(d);lnkpath(p,0,l2);setstatus(mklnk(l2,p->path,d)?L"Acceso directo creado correctamente":L"No se pudo crear el acceso directo");}
  else if(a==6){if(p->busy)return;p->busy=2;p->cancel=0;CreateThread(0,0,finder,(LPVOID)(INT_PTR)i,0,0);}
  else if(a==3){if(!p->path[0])return;wcscpy(d,p->path);PathRemoveFileSpecW(d);ShellExecuteW(hw,L"open",p->path,NULL,d,SW_SHOWNORMAL);}
  else if(a==7){if(!p->path[0])return;WCHAR ar[MAX_PATH+16];swprintf(ar,MAX_PATH+16,L"/select,\"%ls\"",p->path);ShellExecuteW(hw,L"open",L"explorer.exe",ar,NULL,SW_SHOWNORMAL);}
  else if(a==11){swprintf(f,MAX_PATH,L"https://github.com/Luxkor/%ls",p->wn);ShellExecuteW(hw,L"open",f,NULL,NULL,SW_SHOWNORMAL);}
  else if(a==4){
    int del=1;
    if(p->ext){
      swprintf(q,400,L"%ls está vinculada desde:\n%ls\n\nSí = borrar el archivo\nNo = solo quitarla del hub (no se borra nada)",p->dn,p->path);
      int r=MessageBoxW(hw,q,L"Luxkor Hub",MB_YESNOCANCEL|MB_ICONQUESTION);
      if(r==IDCANCEL)return;
      del=(r==IDYES);
    }else{
      swprintf(q,400,L"¿Desinstalar %ls?",p->dn);
      if(MessageBoxW(hw,q,L"Luxkor Hub",MB_YESNO|MB_ICONQUESTION)!=IDYES)return;
    }
    if(del&&p->path[0]){
      if(!DeleteFileW(p->path)&&GetLastError()!=ERROR_FILE_NOT_FOUND){setstatus(L"Cierra la app antes de desinstalarla");return;}
      swprintf(f,MAX_PATH+8,L"%ls.old",p->path);DeleteFileW(f);
    }
    if(del)dellinks(p);wipe(p);swprintf(f,MAX_PATH,del?L"%ls desinstalada":L"%ls quitada del hub",p->dn);setstatus(f);
  }
}

/* ---------- animacion ---------- */
static float hvA[MAXA],bhv[MAXA][13],nvhv[12],hrf,hfb,hsr,hhub,focA,tokA;
static int cur_i=-9,cur_a,pr_on,pr_i,pr_a,rip_i=-9,rip_a,rip_x,rip_y,mxp,myp;
static double rip_t0,t_start;static float smx,smy;
static float ease(float t){if(t<0)t=0;if(t>1)t=1;float u=1-t;return 1-u*u*u;}
static float tow(float c,float g,float k){return fabsf(g-c)>0.01f?c+(g-c)*k:g;}
static UINT32 mixu(UINT32 a,UINT32 b,float t){
  if(t<0)t=0;if(t>1)t=1;
  int r=(int)(((a>>16)&255)*(1-t)+((b>>16)&255)*t+.5f),g=(int)(((a>>8)&255)*(1-t)+((b>>8)&255)*t+.5f),bl=(int)((a&255)*(1-t)+(b&255)*t+.5f);
  return ((UINT32)r<<16)|((UINT32)g<<8)|(UINT32)bl;
}
static int nvidx(int id){return id==NAV_SET?11:id;}
static void kick(void){if(!ticking&&hw&&IsWindowVisible(hw)){ticking=1;tlast=now();SetTimer(hw,3,fxoff()?33:16,0);}}
static int step(void){
  double t=now(),dt=t-tlast;tlast=t;if(dt>0.05)dt=0.05;if(dt<0.001)dt=0.001;
  float kh=1-expf((float)(-dt*16)),ks=1-expf((float)(-dt*13));int act=0;
  if(fabsf(ty-sy)>0.5f){sy+=(ty-sy)*ks;act=1;}else sy=ty;
  {float tg=(float)navitem(nav).top;if(fabsf(tg-navy)>0.5f){navy+=(tg-navy)*ks;act=1;}else navy=tg;}
  for(int i=0;i<N;i++){
    float tg=(hvc==i&&menui<0)?1.f:0.f;hvA[i]=tow(hvA[i],tg,kh);if(hvA[i]!=tg)act=1;
    for(int a=0;a<13;a++){float tb=((menui<0&&hvi==i&&hva==a)||(a==12&&menui==i))?1.f:0.f;bhv[i][a]=tow(bhv[i][a],tb,kh);if(bhv[i][a]!=tb)act=1;}
    App*p=&A[i];if(p->busy){act=1;p->dp+=(p->pct-p->dp)*ks;}else p->dp=0;
    if(t-p->born<0.9)act=1;
  }
  for(int k=0;k<12;k++){int id=k==11?NAV_SET:k;float tg=hvn==id?1.f:0.f;nvhv[k]=tow(nvhv[k],tg,kh);if(nvhv[k]!=tg)act=1;}
  for(int q=0;q<(int)(sizeof TGIDS/sizeof TGIDS[0]);q++){int id=TGIDS[q];float tg=*tgp(id)?1.f:0.f;tga[id]=tow(tga[id],tg,kh);if(tga[id]!=tg)act=1;}
  hrf=tow(hrf,(hvi==-2&&menui<0)?1.f:0.f,kh);hfb=tow(hfb,(hvi==-3&&menui<0)?1.f:0.f,kh);
  hsr=tow(hsr,(hvi==-5)?1.f:0.f,kh);hhub=tow(hhub,(hvi==-7)?1.f:0.f,kh);
  focA=tow(focA,focus==1?1.f:0.f,kh);tokA=tow(tokA,focus==2?1.f:0.f,kh);
  if((hrf!=0&&hrf!=1)||(hfb!=0&&hfb!=1)||(hsr!=0&&hsr!=1)||(hhub!=0&&hhub!=1)||(focA!=0&&focA!=1)||(tokA!=0&&tokA!=1))act=1;
  if(hvc>=0&&menui<0){float dx=mxp-smx,dy=myp-smy;if(fabsf(dx)>0.5f||fabsf(dy)>0.5f){smx+=dx*kh*1.3f;smy+=dy*kh*1.3f;act=1;}}
  if(loading||hubbusy)act=1;
  if(t-t_list<1.1||t-t_nav<0.6||t-sb_t<1.3||t-rip_t0<0.6||t-t_start<0.6)act=1;
  if(status[0]&&!loading&&t-st_t<4.2)act=1;
  if(menui>=0&&t-menu_t0<0.3)act=1;
  if(modal!=-1&&t-modal_t0<0.3)act=1;
  return act;
}

/* ---------- dibujo ---------- */
static GP mkpen(UINT32 col,float w){GP pn;GdipCreatePen1(A_(col),w,2,&pn);GdipSetPenStartCap(pn,2);GdipSetPenEndCap(pn,2);return pn;}
/* brillos: se pre-renderizan una vez como sprites y se dibujan escalados (mucho mas rapido que un degradado de trazado) */
static void*sprA[4];static UINT32 sprbuf[4][128*128];static void*gat;
static void spr_init(void){
  UINT32 cols[4]={K_ACC,K_WARN,K_OK,K_ACC};
  for(int k=0;k<4;k++)for(int y=0;y<128;y++)for(int x=0;x<128;x++){
    float dx=(x-63.5f)/64.f,dy=(y-63.5f)/64.f,d=sqrtf(dx*dx+dy*dy),a;
    if(k<3){a=1.f-d;if(a<0)a=0;}
    else{a=(1.f-d)/0.2f;if(a>1)a=1;if(a<0)a=0;a=a*a*(3-2*a);}
    sprbuf[k][y*128+x]=((UINT32)(a*255.f+.5f)<<24)|(cols[k]&0xFFFFFFu);
  }
  for(int k=0;k<4;k++)GdipCreateBitmapFromScan0(128,128,512,0x26200A,sprbuf[k],&sprA[k]);
  GdipCreateImageAttributes(&gat);
}
static void spr(int k,float cx,float cy,float rx,float ry,float alpha){
  alpha*=galpha;if(alpha<0.004f||!sprA[k]||!gat)return;if(alpha>1.f)alpha=1.f;
  float cm[5][5]={{1,0,0,0,0},{0,1,0,0,0},{0,0,1,0,0},{0,0,0,alpha,0},{0,0,0,0,1}};
  GdipSetImageAttributesColorMatrix(gat,1,TRUE,cm,NULL,0);
  GdipDrawImageRectRectI(G,sprA[k],(int)(cx-rx),(int)(cy-ry),(int)(rx*2),(int)(ry*2),0,0,128,128,2,gat,NULL,NULL);
}
static void radial(float cx,float cy,float rx,float ry,UINT32 col,float alpha){
  if(fxoff())return;spr(col==K_WARN?1:col==K_OK?2:0,cx,cy,rx,ry,alpha);
}
static void vfade(int l,int t,int r,int b,UINT32 c1,UINT32 c2){
  GRI g={l,t,r-l,b-t};GP br;if(g.w<2||g.h<2)return;
  GdipCreateLineBrushFromRectI(&g,c1,c2,1,0,&br);GdipFillRectangleI(G,br,l,t,r-l,b-t);GdipDeleteBrush(br);
}
static void glow(RECT r,int rad,UINT32 col,float amt){
  if(amt<=0.01f||fxoff())return;
  float cx=(r.left+r.right)/2.f,cy=(r.top+r.bottom)/2.f,rx=(r.right-r.left)/2.f/0.8f,ry=(r.bottom-r.top)/2.f/0.8f;
  spr(3,cx,cy,rx,ry,amt*0.12f);
}
/* fondo con resplandores: se dibuja una vez por tamaño y luego solo se copia */
static HDC bgdc;static HBITMAP bgbm,bgob;static int bgcw,bgch,bgw,bgh;
static HBITMAP mkdib(HDC dc,int w,int h){
  BITMAPINFO bi;memset(&bi,0,sizeof bi);bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bi.bmiHeader.biWidth=w;bi.bmiHeader.biHeight=-h;
  bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;void*bits=0;
  return CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&bits,0,0);
}
static void bg_blit(HDC dc){
  if(!bgdc)bgdc=CreateCompatibleDC(dc);
  if(!bgbm||bgcw<W||bgch<H){
    if(bgbm){SelectObject(bgdc,bgob);DeleteObject(bgbm);}
    bgcw=W+128;bgch=H+128;bgbm=mkdib(dc,bgcw,bgch);bgob=SelectObject(bgdc,bgbm);bgw=0;
  }
  if(bgw!=W||bgh!=H){
    RECT all={0,0,bgcw,bgch};FillRect(bgdc,&all,bBg);
    void*g2=0;GdipCreateFromHDC(bgdc,&g2);
    if(g2){void*sv=G;G=g2;GdipSetSmoothingMode(G,4);float sa=galpha;galpha=1;
      spr(0,(float)(W-S(60)),(float)(S(HDR)+S(30)),(float)S(560),(float)S(420),0.075f);
      spr(0,(float)(S(SBW)+S(100)),(float)(H-S(FOOT)),(float)S(420),(float)S(300),0.035f);
      galpha=sa;G=sv;GdipDeleteGraphics(g2);}
    bgw=W;bgh=H;
  }
  BitBlt(dc,0,0,W,H,bgdc,0,0,SRCCOPY);
}
static void shadow(RECT r,int rad,float a){
  float sv=galpha;
  for(int j=3;j>=1;j--){RECT g={r.left-S(3)*j+S(2),r.top-S(2)*j+S(6),r.right+S(3)*j-S(2),r.bottom+S(3)*j+S(6)};galpha=sv*a*0.10f;box(g,rad+S(3)*j,0x010101,0);}
  galpha=sv;
}
static void ripple(RECT r,int rad){
  double d=now()-rip_t0;if(rip_i!=cur_i||rip_a!=cur_a||d>0.55||d<0)return;
  float p=ease((float)(d/0.5)),mr=(float)(r.right-r.left);
  GP cp=rrp((float)r.left,(float)r.top,(float)(r.right-r.left),(float)(r.bottom-r.top),(float)rad);
  float sv=galpha;GdipSetClipPath(G,cp,0);galpha=sv*0.26f*(1.f-(float)(d/0.55));
  dotc((float)rip_x-p*mr,(float)rip_y-p*mr,2*p*mr,0xffffff);
  galpha=sv;GdipResetClip(G);GdipDeletePath(cp);
}
static int pwid(HDC dc,const WCHAR*t){SIZE z;SelectObject(dc,fS);GetTextExtentPoint32W(dc,t,(int)wcslen(t),&z);return S(34)+z.cx;}
static int pill(HDC dc,int x,int y,const WCHAR*t,UINT32 fill,UINT32 line,UINT32 dc2,COLORREF tc,int pulse){
  int w=pwid(dc,t);RECT r={x,y,x+w,y+S(22)};box(r,S(11),fill,line);
  float sv=galpha;if(pulse)galpha=sv*(0.55f+0.45f*sinf((float)(now()*5.0)));
  dotc((float)(x+S(12)),(float)(y+S(7)),(float)S(8),dc2);galpha=sv;
  T(dc,fS,tc,t,x+S(26),y,w-S(26),S(22),DT_VCENTER);return w;
}
/* iconos vectoriales: 1 descargar, 2 actualizar, 3 abrir */
static void bicon(int k,float cx,float cy,UINT32 col){
  GP pn=mkpen(col,(float)S(2));
  if(k==1){GdipDrawLine(G,pn,cx,cy-S(6),cx,cy+S(3));GdipDrawLine(G,pn,cx-S(4),cy-S(1),cx,cy+S(3));GdipDrawLine(G,pn,cx+S(4),cy-S(1),cx,cy+S(3));GdipDrawLine(G,pn,cx-S(6),cy+S(7),cx+S(6),cy+S(7));}
  else if(k==2){float r=(float)S(6);GdipDrawArc(G,pn,cx-r,cy-r,2*r,2*r,40.f,280.f);
    GdipDrawLine(G,pn,cx+r*0.77f,cy-r*0.64f,cx+r*0.77f+S(4),cy-r*0.64f+S(1));GdipDrawLine(G,pn,cx+r*0.77f,cy-r*0.64f,cx+r*0.77f+S(1),cy-r*0.64f-S(4));}
  else if(k==4){RECT q={(int)cx-S(5),(int)cy-S(5),(int)cx+S(5),(int)cy+S(5)};box(q,S(2),col,0);}
  else if(k==3){GP b;POINT pts[3]={{(int)cx-S(3),(int)cy-S(6)},{(int)cx-S(3),(int)cy+S(6)},{(int)cx+S(6),(int)cy}};
    GdipCreateSolidFill(A_(col),&b);GdipFillPolygonI(G,b,pts,3,0);GdipDeleteBrush(b);}
  GdipDeletePen(pn);
}
static void btn(HDC dc,RECT r,const WCHAR*lb,int primary,float hv,int icon){
  if(pr_on&&pr_i==cur_i&&pr_a==cur_a)InflateRect(&r,-S(2),-S(2));
  int rad=(r.bottom-r.top)/2;
  if(primary){
    glow(r,rad,K_ACC,hv);gbox(r,rad,mixu(K_ACC,0xff5566,hv),mixu(0xd91f38,0xe8283f,hv));
    float sv=galpha;galpha=sv*0.30f;GP pn=mkpen(0xffffff,1);GdipDrawLine(G,pn,(float)(r.left+rad),(float)r.top+1.5f,(float)(r.right-rad),(float)r.top+1.5f);GdipDeletePen(pn);galpha=sv;
  }else{
    float sv=galpha;galpha=sv*(0.045f+0.05f*hv);box(r,rad,0xffffff,0);galpha=sv;box(r,rad,0,mixu(K_LINE,0x56566a,hv));
  }
  ripple(r,rad);
  SIZE z;SelectObject(dc,fB);GetTextExtentPoint32W(dc,lb,(int)wcslen(lb),&z);
  int iw=icon?S(24):0,tw=z.cx+iw;if(tw>r.right-r.left-S(8)){icon=0;iw=0;tw=z.cx;}
  int x0=r.left+((r.right-r.left)-tw)/2;
  if(icon)bicon(icon,(float)(x0+S(8)),(float)(r.top+r.bottom)/2,K_INK);
  T(dc,fB,CO(K_INK),lb,x0+iw,r.top,z.cx+S(6),r.bottom-r.top,DT_VCENTER);
}
static void iconbtn(int act,RECT r,float hv){
  int dg=(act==4||act==5);
  if(pr_on&&pr_i==cur_i&&pr_a==cur_a)InflateRect(&r,-S(2),-S(2));
  int rad=(r.bottom-r.top)/2;
  {float sv=galpha;galpha=sv*(0.045f+0.06f*hv);box(r,rad,dg?K_DNG:0xffffff,0);galpha=sv;}
  box(r,rad,0,mixu(K_LINE,dg?0x7a2a38:0x56566a,hv));
  ripple(r,rad);
  float cx=(float)(r.left+r.right)/2,cy=(float)(r.top+r.bottom)/2,d=(float)S(5);UINT32 col=mixu(K_MUT,dg?K_DNG:K_INK,hv);
  if(dg){GP pn=mkpen(col,(float)S(2));GdipDrawLine(G,pn,cx-d,cy-d,cx+d,cy+d);GdipDrawLine(G,pn,cx-d,cy+d,cx+d,cy-d);GdipDeletePen(pn);}
  else if(act==12){dotc(cx-S(7)-S(2),cy-S(2),(float)S(4),col);dotc(cx-S(2),cy-S(2),(float)S(4),col);dotc(cx+S(7)-S(2),cy-S(2),(float)S(4),col);}
}
/* iconos de la barra lateral: 0 cuadricula, 1 instaladas, 2 actualizaciones, 3 categoria, 4 ajustes */
static void nico(int k,float cx,float cy,UINT32 col){
  if(k==0){int q=S(5),g=S(2);RECT a={(int)cx-q-g/2,(int)cy-q-g/2,(int)cx-g/2,(int)cy-g/2},b={(int)cx+g/2,a.top,(int)cx+g/2+q,a.bottom},c={a.left,(int)cy+g/2,a.right,(int)cy+g/2+q},d={b.left,c.top,b.right,c.bottom};
    box(a,S(2),col,0);box(b,S(2),col,0);box(c,S(2),col,0);box(d,S(2),col,0);return;}
  if(k==3){dotc(cx-S(4),cy-S(4),(float)S(8),col);return;}
  GP pn=mkpen(col,(float)S(2));
  if(k==4){GdipDrawLine(G,pn,cx-S(8),cy-S(5),cx+S(8),cy-S(5));GdipDrawLine(G,pn,cx-S(8),cy+S(5),cx+S(8),cy+S(5));GdipDeletePen(pn);dotc(cx-S(5),cy-S(8),(float)S(6),col);dotc(cx+S(1),cy+S(2),(float)S(6),col);return;}
  GdipDrawEllipse(G,pn,cx-S(8),cy-S(8),(float)S(16),(float)S(16));
  if(k==1){GdipDrawLine(G,pn,cx-S(3),cy,cx-S(1),cy+S(3));GdipDrawLine(G,pn,cx-S(1),cy+S(3),cx+S(4),cy-S(3));}
  else{GdipDrawLine(G,pn,cx,cy+S(4),cx,cy-S(4));GdipDrawLine(G,pn,cx-S(3),cy-S(1),cx,cy-S(4));GdipDrawLine(G,pn,cx+S(3),cy-S(1),cx,cy-S(4));}
  GdipDeletePen(pn);
}
static const WCHAR*hint(int i,int a){
  switch(a){
    case 5:return L"Cancelar";
    case 12:return L"Más opciones";
  }
  return NULL;
}
static void TW(HDC dc,HFONT f,COLORREF c,const WCHAR*s,RECT r){
  GdipFlush(G,1);SelectObject(dc,f);SetTextColor(dc,galpha<0.999f?mixc(gbgc,c,galpha):c);
  DrawTextW(dc,s,-1,&r,DT_WORDBREAK|DT_END_ELLIPSIS|DT_NOPREFIX);
}
static RECT modalrc(void){int w=W-S(80);if(w>S(580))w=S(580);int h=S(400);RECT r;r.left=(W-w)/2;r.top=(H-h)/2;r.right=r.left+w;r.bottom=r.top+h;return r;}
static RECT mnow(void){RECT m=modalrc();RECT r={m.right-S(24)-S(170),m.bottom-S(24)-S(40),m.right-S(24),m.bottom-S(24)};return r;}
static RECT mlater(void){RECT n=mnow();RECT r={n.left-S(10)-S(120),n.top,n.left-S(10),n.bottom};return r;}
static RECT mclose(void){RECT m=modalrc();RECT r={m.right-S(24)-S(120),m.bottom-S(24)-S(40),m.right-S(24),m.bottom-S(24)};return r;}

/* campo de texto con foco: devuelve el borde derecho del texto */
static void inputbox(HDC dc,RECT r,const WCHAR*txt,int len,const WCHAR*ph,float fa,int focused){
  int rad=S(12);glow(r,rad,K_ACC,fa*0.8f);
  box(r,rad,mixu(0x15151b,0x1a1a22,fa),mixu(K_LINE,K_ACC,fa));
  int tx0=r.left+S(14),tw0=r.right-S(14)-tx0;
  if(len)T(dc,fM,CO(K_INK),txt,tx0,r.top,tw0,r.bottom-r.top,DT_VCENTER);else T(dc,fM,CO(K_FNT),ph,tx0,r.top,tw0,r.bottom-r.top,DT_VCENTER);
  if(focused&&caret){SIZE z;SelectObject(dc,fM);GetTextExtentPoint32W(dc,txt,len,&z);int cx=tx0+(z.cx<tw0?z.cx:tw0);
    GP pn=mkpen(K_ACC,(float)S(2));GdipDrawLine(G,pn,(float)cx+1,(float)(r.top+S(10)),(float)cx+1,(float)(r.bottom-S(10)));GdipDeletePen(pn);}
}

static void paint_settings(HDC dc,double t){
  int hd=S(HDR),ft=H-S(FOOT);
  for(int k=0;k<NSR;k++){
    const SR*sr=&SRows[k];RECT r=setrow(k);if(r.bottom<hd||r.top>ft)continue;
    float e=ease((float)((t-t_nav-k*0.035)/0.35));galpha=e;gbgc=CO(0x1c1c25);
    OffsetRect(&r,0,(int)((1-e)*S(12)));
    if(sr->type==0){gbgc=CO(K_BG);T(dc,fB,CO(K_MUT),sr->t,r.left+S(6),r.top,r.right-r.left,r.bottom-r.top-S(6),DT_BOTTOM);continue;}
    gbox(r,S(16),0x1f1f28,0x19191f);box(r,S(16),0,K_LINE);
    T(dc,fN,CO(K_INK),sr->t,r.left+S(20),r.top+S(12),r.right-r.left-S(110),S(22),0);
    if(sr->type==1){
      RECT dr={r.left+S(20),r.top+S(36),r.right-S(90),r.bottom-S(6)};TW(dc,fS,CO(K_MUT),sr->d,dr);
      RECT sw=setsw(k);OffsetRect(&sw,0,(int)((1-e)*S(12)));float v=tga[sr->id];
      box(sw,S(13),mixu(0x2a2a35,K_ACC,v),mixu(K_LINE,K_ACC,v));
      dotc((float)(sw.left+S(3))+v*S(22),(float)(sw.top+S(3)),(float)S(20),0xf4f4f7);
    }else if(sr->type==2){
      RECT dr={r.left+S(20),r.top+S(36),r.right-S(20),r.top+S(36)+S(34)};TW(dc,fS,CO(K_MUT),sr->d,dr);
      RECT in=setin(k);OffsetRect(&in,0,(int)((1-e)*S(12)));
      WCHAR m[64];int start=tn>36?tn-36:0,c=0;for(int q=start;q<tn;q++)m[c++]=L'\x2022';m[c]=0;
      inputbox(dc,in,m,c,L"Pega aquí tu token (ghp_…)",tokA,focus==2);
    }else if(sr->type==5){
      RECT dr={r.left+S(20),r.top+S(36),r.right-S(20),r.top+S(36)+S(36)};TW(dc,fS,CO(K_MUT),sr->d,dr);
      int sel=*segp(sr->id);
      for(int j=0;j<3;j++){const WCHAR*o=j==0?sr->o1:j==1?sr->o2:sr->o3;if(!o)continue;RECT b=setseg(k,j);OffsetRect(&b,0,(int)((1-e)*S(12)));cur_i=-100-k;cur_a=50+j;
        btn(dc,b,o,sel==j,(hvi==-100-k&&hva==50+j)?1.f:0.f,0);}
    }else if(sr->type==3){
      RECT dr={r.left+S(20),r.top+S(36),r.right-S(20),r.top+S(36)+S(20)};TW(dc,fS,CO(K_MUT),root,dr);
      for(int j=0;j<2;j++){RECT b=setbtn(k,j);OffsetRect(&b,0,(int)((1-e)*S(12)));int ac=32+j;cur_i=-100-k;cur_a=ac;
        btn(dc,b,j==0?L"Abrir carpeta":L"Cambiar…",j==1,(hvi==-100-k&&hva==ac)?1.f:0.f,0);}
    }else{
      WCHAR v[40],d[160];W16(HUB_VER,v,40);swprintf(d,160,L"Versión %ls · github.com/Luxkor/Luxkor-Hub",v);
      RECT dr={r.left+S(20),r.top+S(36),r.right-S(20),r.top+S(36)+S(20)};TW(dc,fS,CO(K_MUT),d,dr);
      for(int j=0;j<2;j++){RECT b=setbtn(k,j);OffsetRect(&b,0,(int)((1-e)*S(12)));int ac=34+j;cur_i=-100-k;cur_a=ac;
        btn(dc,b,j==0?L"Buscar actualización":L"GitHub",j==0,(hvi==-100-k&&hva==ac)?1.f:0.f,j==0?2:0);}
    }
    galpha=1;
  }
}

static void paint(HDC dc){
  double t=now();
  GdipCreateFromHDC(dc,&G);GdipSetSmoothingMode(G,4);GdipSetInterpolationMode(G,6);GdipSetCompositingQuality(G,1);
  RECT all={0,0,W,H};bg_blit(dc);SetBkMode(dc,TRANSPARENT);
  int hd=S(HDR),ct=ctop(),ft=H-S(FOOT),sb=S(SBW);
  galpha=1;gbgc=CO(K_BG);
  if(nav==NAV_SET){paint_settings(dc,t);galpha=1;}
  else if(N==0&&loading){
    int nsk=cols()*2;
    for(int k=0;k<nsk;k++){
      RECT c=cardrc(k);if(c.bottom<ct||c.top>ft)continue;
      float br=0.5f+0.5f*sinf((float)(t*3.0)+k*0.6f);UINT32 sk=mixu(0x23232c,0x2d2d39,br);
      galpha=ease((float)((t-t_list-k*0.06)/0.4));gbgc=CO(0x1c1c25);
      gbox(c,S(18),0x1f1f28,0x19191f);box(c,S(18),0,K_LINE);
      RECT ic={c.left+S(18),c.top+S(18),c.left+S(66),c.top+S(66)};box(ic,S(14),sk,0);
      int bx=ic.right+S(14),cw=c.right-c.left;
      RECT b1={bx,c.top+S(24),bx+cw/3,c.top+S(38)};box(b1,S(7),sk,0);
      RECT b2={bx,c.top+S(48),bx+cw/5,c.top+S(62)};box(b2,S(7),sk,0);
      RECT b3={c.left+S(18),c.top+S(84),c.right-S(18),c.top+S(96)};box(b3,S(6),sk,0);
      RECT b4={c.left+S(18),c.top+S(104),c.left+cw*2/3,c.top+S(116)};box(b4,S(6),sk,0);
      RECT b5={c.left+S(18),c.bottom-S(52),c.right-S(18),c.bottom-S(16)};box(b5,S(18),mixu(0x1b1b24,0x232330,br),0);
    }
    galpha=1;
  }else if(nv==0){
    float e=ease((float)((t-t_list)/0.4));galpha=e;gbgc=CO(K_BG);
    int cx=sb+(W-sb)/2,cy=ct+S(110);RECT sq={cx-S(36),cy-S(36),cx+S(36),cy+S(36)};
    radial((float)cx,(float)cy,(float)S(110),(float)S(110),K_ACC,0.22f);
    box(sq,S(22),0x1a1a22,K_LINE);
    GP pn=mkpen(K_ACC,(float)S(3));int srch=qn>0;
    if(srch){GdipDrawEllipse(G,pn,(float)(cx-S(10)),(float)(cy-S(10)),(float)S(15),(float)S(15));GdipDrawLine(G,pn,(float)(cx+S(3)),(float)(cy+S(3)),(float)(cx+S(11)),(float)(cy+S(11)));}
    else if(nav==0||nav>=3){GdipDrawLine(G,pn,(float)(cx-S(11)),(float)cy,(float)(cx+S(11)),(float)cy);GdipDrawLine(G,pn,(float)cx,(float)(cy-S(11)),(float)cx,(float)(cy+S(11)));}
    else{GdipDrawLine(G,pn,(float)(cx-S(11)),(float)cy,(float)(cx-S(3)),(float)(cy+S(8)));GdipDrawLine(G,pn,(float)(cx-S(3)),(float)(cy+S(8)),(float)(cx+S(11)),(float)(cy-S(8)));}
    GdipDeletePen(pn);
    const WCHAR*m1=srch?L"Sin resultados":nav==0?L"Aún no hay apps publicadas":nav==1?L"No tienes apps instaladas":nav==2?L"Todo está al día":L"No hay apps en esta categoría";
    const WCHAR*m2=srch?L"Prueba con otro nombre o borra la búsqueda":nav==0?L"Añade el topic luxkor-app a tu repo y publica un Release con el .exe":nav==1?L"Instala alguna desde la pestaña Aplicaciones":nav==2?L"No hay actualizaciones pendientes":L"Añade el topic luxkor-<categoría> al repo de la app";
    T(dc,fN,CO(K_INK),m1,sb,cy+S(56),W-sb,S(28),DT_CENTER);T(dc,fS,CO(K_MUT),m2,sb,cy+S(86),W-sb,S(24),DT_CENTER);
    galpha=1;
  }
  for(int k=0;k<nv;k++){
    int i=vis[k];App*a=&A[i];RECT c=cardrc(k);if(c.bottom<ct||c.top>ft)continue;
    double st0=(a->born>t_list?a->born:t_list)+(k<10?k:10)*0.05;float e=ease((float)((t-st0)/0.4));if(fxoff())e=1.f;
    float hv=hvA[i];int rad=S(18);
    OffsetRect(&c,0,(int)((1-e)*S(18))-(int)(hv*S(3)));
    galpha=e;gbgc=CO(0x1c1c25);
    int upd=isupd(a);
    glow(c,rad,K_ACC,hv*1.4f);
    gbox(c,rad,mixu(0x1f1f28,0x272732,hv),mixu(0x19191f,0x20202a,hv));
    {UINT32 gc=0;float ga=0;
     if(a->busy){gc=K_ACC;ga=0.11f;}else if(upd){gc=K_WARN;ga=0.10f;}else if(a->inst[0]){gc=K_OK;ga=0.07f;}
     if(!fxoff()&&(ga>0||hv>0.01f)){
       GdipSetClipRectI(G,c.left+1,c.top+1,c.right-c.left-2,c.bottom-c.top-2,0);
       if(ga>0)radial((float)(c.right-S(70)),(float)(c.top+S(34)),(float)S(150),(float)S(100),gc,ga);
       if(hv>0.01f){float lx=(float)(c.left+S(24)),rx2=(float)(c.right-S(24)),ty2=(float)(c.top+S(24)),by=(float)(c.bottom-S(24));
         float sx=smx<lx?lx:(smx>rx2?rx2:smx),sy2=smy<ty2?ty2:(smy>by?by:smy);radial(sx,sy2,(float)S(190),(float)S(190),K_ACC,0.14f*hv);}
       GdipResetClip(G);}}
    box(c,rad,0,mixu(K_LINE,0x7a2a38,hv));
    {float sv=galpha;galpha=sv*(0.05f+0.05f*hv);GP pn=mkpen(0xffffff,1);GdipDrawLine(G,pn,(float)(c.left+rad),(float)c.top+1.5f,(float)(c.right-rad),(float)c.top+1.5f);GdipDeletePen(pn);galpha=sv;}
    RECT ic={c.left+S(18),c.top+S(18),c.left+S(66),c.top+S(66)};
    radial((float)(ic.left+S(24)),(float)(ic.top+S(24)),(float)S(50),(float)S(50),K_ACC,0.26f+0.18f*hv);
    gbox(ic,S(14),K_ACC,0xc4162b);
    if(a->icon)GdipDrawImageRectI(G,a->icon,ic.left,ic.top,S(48),S(48));
    if(a->busy){
      float sv=galpha;GP pn;
      if(a->busy==1){galpha=sv*0.16f;pn=mkpen(K_ACC,(float)S(3));GdipDrawArc(G,pn,(float)(ic.left-S(5)),(float)(ic.top-S(5)),(float)S(58),(float)S(58),0.f,360.f);GdipDeletePen(pn);
        galpha=sv;pn=mkpen(K_ACC,(float)S(3));GdipDrawArc(G,pn,(float)(ic.left-S(5)),(float)(ic.top-S(5)),(float)S(58),(float)S(58),-90.f,a->dp*3.6f);GdipDeletePen(pn);}
      else{pn=mkpen(K_WARN,(float)S(3));GdipDrawArc(G,pn,(float)(ic.left-S(5)),(float)(ic.top-S(5)),(float)S(58),(float)S(58),(float)fmod(t*360.0,360.0),80.f);GdipDeletePen(pn);}
    }
    if(!a->icon){WCHAR l[2]={towupper(a->wn[0]),0};T(dc,fI,CO(K_INK),l,ic.left,ic.top,S(48),S(48),DT_CENTER|DT_VCENTER);}
    int tx=ic.right+S(14);
    int rw=0;
    if(a->running){rw=pwid(dc,L"Abierta");pill(dc,c.right-S(18)-rw,c.top+S(18),L"Abierta",0x0e211a,0x1a4a38,K_OK,CO(K_OK),1);rw+=S(8);}
    T(dc,fN,CO(K_INK),a->dn,tx,c.top+S(19),c.right-S(18)-tx-rw,S(22),0);
    const WCHAR*pt;UINT32 pf,pb,pd;COLORREF pc;int pul=0;
    if(a->busy==2){pt=L"Buscando";pf=0x211a0e;pb=0x4a3a14;pd=K_WARN;pc=CO(K_WARN);pul=1;}
    else if(a->busy){pt=L"Descargando";pf=0x1c1318;pb=0x4a1f2a;pd=K_ACC;pc=CO(K_DNG);pul=1;}
    else if(upd){pt=L"Actualización";pf=0x211a0e;pb=0x4a3a14;pd=K_WARN;pc=CO(K_WARN);}
    else if(a->inst[0]){pt=L"Instalada";pf=0x0e211a;pb=0x1a4a38;pd=K_OK;pc=CO(K_OK);}
    else{pt=L"No instalada";pf=0x15151b;pb=K_LINE;pd=K_FNT;pc=CO(K_MUT);}
    int pw=pill(dc,tx,c.top+S(45),pt,pf,pb,pd,pc,pul);
    WCHAR vs[100],v1[40],v2[40];W16(a->tag,v2,40);
    if(a->inst[0]){W16(a->inst,v1,40);if(upd)swprintf(vs,100,L"%ls → %ls",v1,v2);else wcscpy(vs,v1);}else wcscpy(vs,v2);
    {int vx=tx+pw+S(8);T(dc,fS,CO(K_FNT),vs,vx,c.top+S(45),c.right-S(18)-vx,S(22),DT_RIGHT|DT_VCENTER);}
    {RECT dr={c.left+S(18),c.top+S(82),c.right-S(18),c.top+S(82)+S(36)};TW(dc,fS,CO(K_MUT),a->desc[0]?a->desc:L"Sin descripción",dr);}
    if(a->busy){
      int rt=c.bottom-S(54),x0=c.left+S(18),x1=c.right-S(18)-S(48);
      RECT tr={x0,rt+S(28),x1,rt+S(34)};box(tr,S(3),0x0f0f14,0);
      if(a->busy==1){
        RECT fr=tr;fr.right=tr.left+(int)((tr.right-tr.left)*a->dp/100.f);
        if(fr.right-fr.left>S(6)){
          gbox(fr,S(3),K_ACC,0xd91f38);
          float sh=(float)fmod(t*0.9,1.0);int wd=S(46),sx=fr.left+(int)((fr.right-fr.left+wd)*sh)-wd;
          int l1=sx<fr.left?fr.left:sx,r1=sx+wd>fr.right?fr.right:sx+wd;
          if(r1-l1>S(6)){float sv=galpha;galpha=sv*0.30f;RECT hl={l1,fr.top,r1,fr.bottom};box(hl,S(3),0xffffff,0);galpha=sv;}
        }
      }else{
        float sh=(float)fmod(t*0.8,1.0);int wd=(tr.right-tr.left)/4,sx=tr.left+(int)((tr.right-tr.left+wd)*sh)-wd;
        int l1=sx<tr.left?tr.left:sx,r1=sx+wd>tr.right?tr.right:sx+wd;
        if(r1-l1>S(6)){RECT sg={l1,tr.top,r1,tr.bottom};gbox(sg,S(3),K_ACC,0xd91f38);}
      }
      WCHAR pp[64];if(a->busy==2)wcscpy(pp,L"Buscando en tu PC…");else if(a->total)swprintf(pp,64,L"%.1f / %.1f MB · %d%%",a->done/1048576.0,a->total/1048576.0,a->pct);else wcscpy(pp,L"Descargando…");
      T(dc,fS,CO(K_MUT),pp,x0,rt+S(2),x1-x0,S(20),0);
      {int ac2[4];RECT br[4];btns(i,c,ac2,br);cur_i=i;cur_a=5;iconbtn(5,br[0],bhv[i][5]);}
    }else{
      int ac2[4];RECT br[4];int n=btns(i,c,ac2,br);
      for(int j=0;j<n;j++){
        float hb=bhv[i][ac2[j]];cur_i=i;cur_a=ac2[j];
        if(ac2[j]==12)iconbtn(12,br[j],hb);
        else btn(dc,br[j],ac2[j]==1?(a->inst[0]?L"Actualizar":L"Instalar"):ac2[j]==3?L"Abrir":ac2[j]==16?L"Cerrar":L"Cerrar y actualizar",j==0,hb,ac2[j]==1?(a->inst[0]?2:1):ac2[j]==3?3:ac2[j]==16?4:2);
      }
    }
    galpha=1;
  }
  GdipFlush(G,1);galpha=1;
  /* ---- sombras de desplazamiento ---- */
  {float mx=maxs();
   if(mx>0){float a1=fminf(sy/30.f,1.f)*0.55f,a2=fminf((mx-sy)/30.f,1.f)*0.55f;
     if(a1>0.01f)vfade(sb,ct,W,ct+S(20),((UINT32)(a1*255)<<24),0);
     if(a2>0.01f)vfade(sb,ft-S(20),W,ft,0,((UINT32)(a2*255)<<24));}}
  /* ---- barra lateral ---- */
  GdipFlush(G,1);
  {RECT sr=all;sr.right=sb;FillRect(dc,&sr,bSd);RECT ln={sb-1,0,sb,H};FillRect(dc,&ln,bLn);}
  gbgc=CO(K_SIDE);
  {RECT lg={S(18),S(20),S(66),S(68)};
   radial((float)(lg.left+S(24)),(float)(lg.top+S(24)),(float)S(70),(float)S(70),K_ACC,0.28f);
   if(logo){GdipDrawImageRectI(G,logo,lg.left,lg.top,S(48),S(48));}
   else{gbox(lg,S(14),K_ACC,0xc4162b);T(dc,fL,CO(K_INK),L"L",lg.left,lg.top,S(48),S(48),DT_CENTER|DT_VCENTER);}
   T(dc,fL,CO(K_INK),L"Luxkor",S(80),S(22),S(140),S(26),0);
   T(dc,fS,CO(K_MUT),L"Hub de aplicaciones",S(80),S(48),S(150),S(20),0);}
  {int nc=catvis();
   for(int id=0;id<3+nc;id++){if(id==3&&nc==0)break;RECT r=navitem(id);int ix=nvidx(id);if(nvhv[ix]>0.01f)box(r,S(12),mixu(K_SIDE,0x15151b,nvhv[ix]),0);}
   {RECT r=navitem(NAV_SET);if(nvhv[11]>0.01f)box(r,S(12),mixu(K_SIDE,0x15151b,nvhv[11]),0);}
   if(nc>0)T(dc,fS,CO(K_FNT),L"CATEGORÍAS",S(24),S(100)+3*S(46)+S(8),S(160),S(20),0);
   {RECT ar=navitem(nav);int hh=ar.bottom-ar.top;ar.top=(int)navy;ar.bottom=ar.top+hh;glow(ar,S(12),K_ACC,0.9f);gbox(ar,S(12),0x2a1419,0x1c1318);box(ar,S(12),0,0x4a1f2a);
    RECT bar={ar.left+S(5),ar.top+S(11),ar.left+S(8),ar.bottom-S(11)};gbox(bar,S(2),K_ACC,0xd91f38);}
   for(int id=0;id<3+nc+1;id++){
     int cid=id<3+nc?id:NAV_SET;if(id>=3&&id<3+nc&&nc==0)continue;
     RECT r=navitem(cid);int ix=nvidx(cid);
     float near_=1-fabsf(navy-(float)r.top)/(float)S(46);if(near_<0)near_=0;float w=near_>nvhv[ix]?near_:nvhv[ix];
     int ik=cid<3?cid:cid==NAV_SET?4:3;
     nico(ik,(float)(r.left+S(26)),(float)(r.top+r.bottom)/2,mixu(K_FNT,K_ACC,near_));
     const WCHAR*lab=cid<3?NAVL[cid]:cid==NAV_SET?L"Ajustes":cats[cid-3];
     T(dc,fB,mixc(CO(K_MUT),CO(K_INK),w),lab,r.left+S(46),r.top,r.right-r.left-(cid==NAV_SET?S(52):S(100)),r.bottom-r.top,DT_VCENTER);
     if(cid!=NAV_SET){
       WCHAR n[16];int cn=cid<3?cnt(cid):cntcat(cid-3);swprintf(n,16,L"%d",cn);
       int pwd=cn>9?S(36):S(30);RECT cp={r.right-S(12)-pwd,r.top+(r.bottom-r.top-S(20))/2,r.right-S(12),r.top+(r.bottom-r.top-S(20))/2+S(20)};
       int up=(cid==2&&cn>0);box(cp,S(10),up?0x211a0e:0x15151b,up?0x4a3a14:K_LINE);
       T(dc,fS,CO(up?K_WARN:K_MUT),n,cp.left,cp.top,pwd,S(20),DT_CENTER|DT_VCENTER);
     }
   }}
  if(hubnew[0]){
    RECT hb=hubrc();box(hb,S(16),0x1c1318,0x4a1f2a);radial((float)(hb.right-S(20)),(float)hb.top,(float)S(110),(float)S(70),K_ACC,0.18f);
    WCHAR hv2[60];W16(hubnew,hv2,40);T(dc,fB,CO(K_INK),L"Nueva versión del hub",hb.left+S(14),hb.top+S(10),hb.right-hb.left-S(28),S(20),0);
    T(dc,fS,CO(K_MUT),hv2,hb.left+S(14),hb.top+S(29),hb.right-hb.left-S(28),S(18),0);
    RECT bb=hubbtn();
    if(hubbusy){RECT tr={bb.left,bb.top+S(12),bb.right,bb.top+S(18)};box(tr,S(3),0x0f0f14,0);RECT fr=tr;fr.right=tr.left+(tr.right-tr.left)*hubpct/100;if(fr.right-fr.left>S(6))gbox(fr,S(3),K_ACC,0xd91f38);}
    else{cur_i=-7;cur_a=40;btn(dc,bb,L"Actualizar hub",1,hhub,2);}
  }
  {RECT ac3={S(12),H-S(68),sb-S(12),H-S(16)};box(ac3,S(16),0x0f0f14,K_LINE);
   RECT av={ac3.left+S(10),ac3.top+S(10),ac3.left+S(42),ac3.top+S(42)};gbox(av,S(16),K_ACC,0xc4162b);
   T(dc,fB,CO(K_INK),L"L",av.left,av.top,S(32),S(32),DT_CENTER|DT_VCENTER);
   T(dc,fB,CO(K_INK),L"Luxkor",ac3.left+S(52),ac3.top+S(8),S(120),S(20),0);
   T(dc,fS,CO(K_FNT),L"github.com/Luxkor",ac3.left+S(52),ac3.top+S(27),S(150),S(18),0);}
  /* ---- cabecera y barra de herramientas ---- */
  GdipFlush(G,1);
  {RECT hr={sb,0,W,ct};FillRect(dc,&hr,bBg);RECT ln={sb,ct-1,W,ct};FillRect(dc,&ln,bLn);}
  gbgc=CO(K_BG);
  {float p=ease((float)((t-t_nav)/0.3));galpha=p;int dy=(int)((1-p)*S(8));
   T(dc,fT,CO(K_INK),navtitle(),sb+S(PAD),S(9)+dy,S(360),S(30),0);
   T(dc,fS,CO(K_MUT),navsub(),sb+S(PAD),S(39)+dy,S(460),S(20),0);galpha=1;}
  {RECT rf=refr();cur_i=-2;cur_a=9;
   if(loading){
     box(rf,(rf.bottom-rf.top)/2,0x15151b,K_LINE);
     float cx=(float)(rf.left+S(22)),cy=(float)((rf.top+rf.bottom)/2);GP pn=mkpen(K_MUT,(float)S(2));
     GdipDrawArc(G,pn,cx-S(7),cy-S(7),(float)S(14),(float)S(14),(float)fmod(t*300.0,360.0),270.f);GdipDeletePen(pn);
     T(dc,fB,CO(K_MUT),L"Buscando…",rf.left+S(38),rf.top,rf.right-rf.left-S(42),rf.bottom-rf.top,DT_VCENTER);
   }else btn(dc,rf,L"Actualizar",1,hrf,2);
   const WCHAR*pt=loading?L"Buscando…":neterr?L"Sin conexión":L"Conectado";
   UINT32 pf=loading?0x211a0e:neterr?0x1c1318:0x0e211a,pb=loading?0x4a3a14:neterr?0x4a1f2a:0x1a4a38,pd=loading?K_WARN:neterr?K_DNG:K_OK;
   int w=pwid(dc,pt);pill(dc,rf.left-S(12)-w,(hd-S(22))/2,pt,pf,pb,pd,CO(pd),loading);}
  if(nav!=NAV_SET){
    RECT sr=searchrc();int rad=(sr.bottom-sr.top)/2;
    glow(sr,rad,K_ACC,focA*0.9f);box(sr,rad,mixu(0x15151b,0x1a1a22,focA),mixu(K_LINE,K_ACC,focA));
    {float cx=(float)(sr.left+S(23)),cy=(float)((sr.top+sr.bottom)/2);GP pn=mkpen(mixu(K_FNT,K_ACC,focA),(float)S(2));
     GdipDrawEllipse(G,pn,cx-S(7),cy-S(7),(float)S(11),(float)S(11));GdipDrawLine(G,pn,cx+S(2),cy+S(2),cx+S(7),cy+S(7));GdipDeletePen(pn);}
    {int tx0=sr.left+S(42),tw0=sr.right-S(44)-tx0;
     if(qn)T(dc,fM,CO(K_INK),qb,tx0,sr.top,tw0,sr.bottom-sr.top,DT_VCENTER);else T(dc,fM,CO(K_FNT),L"Buscar apps…",tx0,sr.top,tw0,sr.bottom-sr.top,DT_VCENTER);
     if(focus==1&&caret){SIZE z;SelectObject(dc,fM);GetTextExtentPoint32W(dc,qb,qn,&z);int cx=tx0+(z.cx<tw0?z.cx:tw0);
       GP pn=mkpen(K_ACC,(float)S(2));GdipDrawLine(G,pn,(float)cx+1,(float)(sr.top+S(11)),(float)cx+1,(float)(sr.bottom-S(11)));GdipDeletePen(pn);}}
    if(qn){RECT cr=clearrc();box(cr,(cr.bottom-cr.top)/2,hvi==-6?0x3a3a48:0x2a2a35,0);
      float cx=(float)(cr.left+cr.right)/2,cy=(float)(cr.top+cr.bottom)/2,d=(float)S(4);GP pn=mkpen(K_INK,(float)S(2));
      GdipDrawLine(G,pn,cx-d,cy-d,cx+d,cy+d);GdipDrawLine(G,pn,cx-d,cy+d,cx+d,cy-d);GdipDeletePen(pn);}
    cur_i=-5;cur_a=21;btn(dc,sortrc(),SORTL[sortm],0,hsr,0);
  }
  /* ---- pie ---- */
  GdipFlush(G,1);
  {RECT fr={sb,ft,W,H};FillRect(dc,&fr,bBg);RECT ln={sb,ft,W,ft+1};FillRect(dc,&ln,bLn);
   WCHAR tt[120];int nu=cnt(2);swprintf(tt,120,L"%d apps · %d instaladas",N,cnt(1));
   T(dc,fS,CO(K_MUT),tt,sb+S(PAD),ft+1,S(220),H-ft-1,DT_VCENTER);
   if(hvi>=0&&hint(hvi,hva))T(dc,fS,CO(K_FNT),hint(hvi,hva),sb+S(PAD)+S(230),ft+1,W-sb-S(PAD)*2-S(230)-S(216),H-ft-1,DT_VCENTER|DT_RIGHT);
   RECT fb=footbtn();WCHAR bt[60];if(nu)swprintf(bt,60,L"Actualizar todo (%d)",nu);else wcscpy(bt,L"Todo al día");
   cur_i=-3;cur_a=8;
   if(nu)btn(dc,fb,bt,1,hfb,2);else{box(fb,(fb.bottom-fb.top)/2,0x15151b,K_LINE);T(dc,fB,CO(K_FNT),bt,fb.left,fb.top,fb.right-fb.left,fb.bottom-fb.top,DT_CENTER|DT_VCENTER);}}
  /* ---- barra de scroll ---- */
  {float mx=maxs();
   if(mx>0){
     double since=t-sb_t;float v=since<0.9?1.f:1.f-(float)((since-0.9)/0.3);if(drag)v=1;
     if(v>0.01f){int vh=view_h(),th=thumbh(),t0=ct+(int)(sy/mx*(vh-th));int wd=drag?S(7):S(5);
       RECT sbr={W-S(10)-wd/2,t0,W-S(10)+wd/2+1,t0+th};galpha=v;gbgc=CO(K_BG);box(sbr,wd/2,drag?K_ACC:0x3a3a48,0);galpha=1;}
   }}
  /* ---- aviso flotante ---- */
  {double ts=t-st_t;
   if(status[0]&&!loading&&ts<4.0){
     float pin=ease((float)(ts/0.3)),pout=ts>3.4?1.f-(float)((ts-3.4)/0.6):1.f;if(pout<0)pout=0;float al=pin*pout;
     int isE=(wcsstr(status,L"No se pudo")||wcsstr(status,L"Error")||wcsstr(status,L"Cierra")||wcsstr(status,L"no es un"))?1:0;
     int isO=(wcsstr(status,L"correctamente")||wcsstr(status,L"desinstalada")||wcsstr(status,L"encontrada")||wcsstr(status,L"vinculada")||wcsstr(status,L"quitada")||wcsstr(status,L"cambiada")||wcsstr(status,L"actualizado"))?1:0;
     UINT32 dcol=isE?K_DNG:isO?K_OK:K_ACC;
     SIZE z;SelectObject(dc,fB);GetTextExtentPoint32W(dc,status,(int)wcslen(status),&z);
     int tw=z.cx,mw=W-sb-S(120);if(tw>mw)tw=mw;int w2=tw+S(62),h2=S(46);
     RECT tr;tr.left=sb+(W-sb-w2)/2;tr.top=ft-S(24)-h2+(int)((1-pin)*S(20));tr.right=tr.left+w2;tr.bottom=tr.top+h2;
     galpha=al;gbgc=CO(0x1a1a22);shadow(tr,h2/2,1.f);
     box(tr,h2/2,0x1a1a22,0x3a3a48);dotc((float)(tr.left+S(18)),(float)(tr.top+h2/2-S(4)),(float)S(8),dcol);
     T(dc,fB,CO(K_INK),status,tr.left+S(36),tr.top,tw+S(8),h2,DT_VCENTER);
     galpha=1;}}
  /* ---- menu emergente ---- */
  if(menui>=0&&menui<N){
    float p=ease((float)((t-menu_t0)/0.16));RECT m=menurc();OffsetRect(&m,0,(int)((1-p)*S(-8)));int sp=msep();
    galpha=p;shadow(m,S(14),1.f);gbgc=CO(0x1a1a22);box(m,S(14),0x1a1a22,0x3a3a48);
    for(int k=0;k<mn;k++){
      RECT it={m.left+S(6),m.top+moff(k),m.right-S(6),m.top+moff(k)+S(34)};
      if(k==sp){GP pn=mkpen(K_LINE,1);GdipDrawLine(G,pn,(float)(m.left+S(14)),(float)(it.top-S(5)),(float)(m.right-S(14)),(float)(it.top-S(5)));GdipDeletePen(pn);}
      if(mhv==k)box(it,S(10),mact[k]==4?0x1c1318:0x2a2a35,0);
      T(dc,fS,CO(mact[k]==4?K_DNG:K_INK),mlabel(menui,mact[k]),it.left+S(12),it.top,it.right-it.left-S(16),S(34),DT_VCENTER);
    }
    galpha=1;
  }
  /* ---- ventana modal: novedades de la version ---- */
  if(modal>=0&&modal<N){
    App*a=&A[modal];float p=ease((float)((t-modal_t0)/0.22));
    {GP b;galpha=p*0.62f;GdipCreateSolidFill(A_(0x050507),&b);GdipFillRectangleI(G,b,0,0,W,H);GdipDeleteBrush(b);}
    RECT m=modalrc();OffsetRect(&m,0,(int)((1-p)*S(18)));galpha=p;gbgc=CO(0x1c1c25);
    shadow(m,S(20),1.4f);gbox(m,S(20),0x1f1f28,0x19191f);box(m,S(20),0,0x3a3a48);
    RECT ic={m.left+S(24),m.top+S(24),m.left+S(72),m.top+S(72)};gbox(ic,S(14),K_ACC,0xc4162b);
    if(a->icon)GdipDrawImageRectI(G,a->icon,ic.left,ic.top,S(48),S(48));
    else{WCHAR l[2]={towupper(a->wn[0]),0};T(dc,fI,CO(K_INK),l,ic.left,ic.top,S(48),S(48),DT_CENTER|DT_VCENTER);}
    T(dc,fL,CO(K_INK),a->dn,m.left+S(88),m.top+S(22),m.right-m.left-S(112),S(28),0);
    {WCHAR v[40],d[120];W16(a->tag,v,40);WCHAR dt[16]=L"";if(a->pub[0]){char ds[12];snprintf(ds,11,"%s",a->pub);W16(ds,dt,16);}
     swprintf(d,120,dt[0]?L"Versión %ls · %ls":L"Versión %ls",v,dt);T(dc,fS,CO(K_MUT),d,m.left+S(88),m.top+S(50),m.right-m.left-S(112),S(20),0);}
    {GP pn=mkpen(K_LINE,1);GdipDrawLine(G,pn,(float)(m.left+S(24)),(float)(m.top+S(88)),(float)(m.right-S(24)),(float)(m.top+S(88)));GdipDeletePen(pn);}
    T(dc,fB,CO(K_INK),L"Novedades de esta versión",m.left+S(24),m.top+S(100),m.right-m.left-S(48),S(22),0);
    {RECT tr={m.left+S(24),m.top+S(130),m.right-S(24),m.bottom-S(84)};TW(dc,fM,CO(K_MUT),a->notes[0]?a->notes:L"Esta versión no incluye notas.",tr);}
    {RECT cb=mclose();OffsetRect(&cb,0,(int)((1-p)*S(18)));cur_i=-9;cur_a=0;btn(dc,cb,L"Cerrar",1,0,0);}
    galpha=1;
  }
  if(modal==-2){
    float p=ease((float)((t-modal_t0)/0.22));
    {GP b;galpha=p*0.62f;GdipCreateSolidFill(A_(0x050507),&b);GdipFillRectangleI(G,b,0,0,W,H);GdipDeleteBrush(b);}
    RECT m=modalrc();OffsetRect(&m,0,(int)((1-p)*S(18)));galpha=p;gbgc=CO(0x1c1c25);
    shadow(m,S(20),1.4f);gbox(m,S(20),0x1f1f28,0x19191f);box(m,S(20),0,0x3a3a48);
    {RECT ic={m.left+S(24),m.top+S(24),m.left+S(72),m.top+S(72)};radial((float)(ic.left+S(24)),(float)(ic.top+S(24)),(float)S(70),(float)S(70),K_ACC,0.28f);
     if(logo)GdipDrawImageRectI(G,logo,ic.left,ic.top,S(48),S(48));else gbox(ic,S(14),K_ACC,0xc4162b);}
    T(dc,fL,CO(K_INK),L"Actualización de Luxkor Hub",m.left+S(88),m.top+S(22),m.right-m.left-S(112),S(28),0);
    {WCHAR cur[40],nv2[40],d[160],dt[16]=L"";W16(HUB_VER,cur,40);W16(hubnew,nv2,40);if(hubpub[0]){char ds[12];snprintf(ds,11,"%s",hubpub);W16(ds,dt,16);}
     swprintf(d,160,dt[0]?L"%ls → %ls · %ls":L"%ls → %ls",cur,nv2,dt);T(dc,fS,CO(K_MUT),d,m.left+S(88),m.top+S(50),m.right-m.left-S(112),S(20),0);}
    {GP pn=mkpen(K_LINE,1);GdipDrawLine(G,pn,(float)(m.left+S(24)),(float)(m.top+S(88)),(float)(m.right-S(24)),(float)(m.top+S(88)));GdipDeletePen(pn);}
    T(dc,fB,CO(K_INK),L"Novedades de esta versión",m.left+S(24),m.top+S(100),m.right-m.left-S(48),S(22),0);
    {RECT tr={m.left+S(24),m.top+S(130),m.right-S(24),m.bottom-S(90)};TW(dc,fM,CO(K_MUT),hubnotes[0]?hubnotes:L"Esta versión no incluye notas.",tr);}
    if(hubbusy){
      RECT tr={m.left+S(24),m.bottom-S(44),m.right-S(24),m.bottom-S(36)};box(tr,S(4),0x0f0f14,0);
      int pc=hubphase==2?100:hubpct;RECT fr=tr;fr.right=tr.left+(tr.right-tr.left)*pc/100;if(fr.right-fr.left>S(8))gbox(fr,S(4),K_ACC,0xd91f38);
      WCHAR pp[80];if(hubphase==2)wcscpy(pp,L"Instalando y reiniciando…");else swprintf(pp,80,L"Descargando… %d%%",(int)hubpct);
      T(dc,fS,CO(K_MUT),pp,m.left+S(24),m.bottom-S(72),m.right-m.left-S(48),S(22),0);
    }else{
      RECT nb=mnow(),lt=mlater();OffsetRect(&nb,0,(int)((1-p)*S(18)));OffsetRect(&lt,0,(int)((1-p)*S(18)));
      cur_i=-9;cur_a=1;btn(dc,nb,L"Actualizar ahora",1,0,2);cur_i=-9;cur_a=2;btn(dc,lt,L"Más tarde",0,0,0);
    }
    galpha=1;
  }
  /* ---- entrada: fundido desde el fondo al abrir ---- */
  {float f=1.f-ease((float)((t-t_start)/0.5));
   if(f>0.01f){GP b;galpha=f;GdipCreateSolidFill(A_(K_BG),&b);GdipFillRectangleI(G,b,0,0,W,H);GdipDeleteBrush(b);galpha=1;}}
  GdipFlush(G,1);GdipDeleteGraphics(G);G=0;
}

static void scrollto(int y){
  float m=maxs();int vh=view_h(),th=thumbh();if(vh-th<=0)return;
  float r=(float)(y-ctop()-th/2)/(vh-th);sy=ty=r*m;clampy();sb_t=now();InvalidateRect(hw,0,FALSE);
}
static NOTIFYICONDATAW nid;
static void tray_add(void){
  if(trayon)return;memset(&nid,0,sizeof nid);nid.cbSize=sizeof nid;nid.hWnd=hw;nid.uID=1;
  nid.uFlags=NIF_ICON|NIF_MESSAGE|NIF_TIP;nid.uCallbackMessage=WM_APP+10;
  nid.hIcon=(HICON)LoadImageW(GetModuleHandleW(0),MAKEINTRESOURCEW(1),IMAGE_ICON,GetSystemMetrics(SM_CXSMICON),GetSystemMetrics(SM_CYSMICON),0);
  wcscpy(nid.szTip,L"Luxkor Hub");Shell_NotifyIconW(NIM_ADD,&nid);trayon=1;
}
static void tray_del(void){if(!trayon)return;Shell_NotifyIconW(NIM_DELETE,&nid);if(nid.hIcon)DestroyIcon(nid.hIcon);nid.hIcon=0;trayon=0;}
static void tray_balloon(const WCHAR*title,const WCHAR*msg){
  if(!trayon)return;NOTIFYICONDATAW n=nid;n.uFlags=NIF_INFO;wcsncpy(n.szInfoTitle,title,63);wcsncpy(n.szInfo,msg,255);n.dwInfoFlags=NIIF_INFO;Shell_NotifyIconW(NIM_MODIFY,&n);
}
static void win_hide(void){KillTimer(hw,6);KillTimer(hw,3);ticking=0;tray_add();ShowWindow(hw,SW_HIDE);}
static void win_show(void){
  tray_del();if(IsIconic(hw))ShowWindow(hw,SW_RESTORE);ShowWindow(hw,SW_SHOW);SetForegroundWindow(hw);
  SetTimer(hw,6,3000,0);refresh_running();t_list=now();
  if(hubnew[0]&&s_hubmode==0&&strcmp(hubprompted,hubnew)&&modal==-1){modal=-2;modal_t0=now();snprintf(hubprompted,40,"%s",hubnew);}
  InvalidateRect(hw,0,FALSE);kick();
}
static void hub_start_update(void){
  if(hubbusy||!hubnew[0])return;
  for(int i=0;i<N;i++)if(A[i].busy){setstatus(L"Espera a que terminen las descargas en curso");return;}
  CreateThread(0,0,hubupd,0,0,0);
}
static void setfocus(HWND h,int f){
  int pf=focus;if(f==pf)return;focus=f;caret=1;
  if(f)SetTimer(h,5,530,0);else KillTimer(h,5);
  if(pf==2){WideCharToMultiByte(CP_UTF8,0,tkb,-1,token,200,0,0);settings_save();}
  InvalidateRect(h,0,FALSE);kick();
}
static void setact(int k,int a){
  const SR*r=&SRows[k];
  if(a>=50&&a<=52){*segp(r->id)=a-50;if(r->id==9)lowq=0;settings_save();return;}
  if(a==30){int*p=tgp(r->id);*p=!*p;settings_save();if(r->id==10||r->id==11)autostart_apply();
    if(r->id==2){if(*p)SetTimer(hw,4,3600000,0);else KillTimer(hw,4);}
    if(r->id==4&&*p)CreateThread(0,0,hubcheck,0,0,0);}
  else if(a==32){WCHAR tmp[MAX_PATH];wcscpy(tmp,root);mkdirs(tmp);ShellExecuteW(hw,L"open",root,NULL,NULL,SW_SHOWNORMAL);}
  else if(a==33){
    BROWSEINFOW bi;memset(&bi,0,sizeof bi);bi.hwndOwner=hw;bi.lpszTitle=L"Elige la carpeta donde instalar las apps";bi.ulFlags=BIF_RETURNONLYFSDIRS|BIF_NEWDIALOGSTYLE;
    LPITEMIDLIST pid=SHBrowseForFolderW(&bi);
    if(pid){WCHAR pth[MAX_PATH];
      if(SHGetPathFromIDListW(pid,pth)){wcscpy(root,pth);settings_save();
        for(int i=0;i<N;i++){if(A[i].busy)continue;readver(&A[i]);resolve(&A[i]);}
        setstatus(L"Carpeta de instalación cambiada (las apps ya instaladas no se mueven)");rebuild();}
      CoTaskMemFree(pid);}
  }
  else if(a==34){CreateThread(0,0,hubcheck,(LPVOID)1,0,0);}
  else if(a==35){ShellExecuteW(hw,L"open",L"https://github.com/Luxkor/Luxkor-Hub",NULL,NULL,SW_SHOWNORMAL);}
}

static LRESULT CALLBACK WP(HWND h,UINT m,WPARAM w,LPARAM l){
  static HDC md;static HBITMAP bm,ob;static int bw,bh;
  switch(m){
  case WM_CREATE:{BOOL d=1;DwmSetWindowAttribute(h,20,&d,sizeof d);COLORREF c=RGB(15,15,20);DwmSetWindowAttribute(h,35,&c,sizeof c);return 0;}
  case WM_SIZE:menuclose();W=LOWORD(l);H=HIWORD(l);clampy();InvalidateRect(h,0,FALSE);return 0;
  case WM_GETMINMAXINFO:{MINMAXINFO*mi=(MINMAXINFO*)l;mi->ptMinTrackSize.x=S(820);mi->ptMinTrackSize.y=S(600);return 0;}
  case WM_ERASEBKGND:return 1;
  case WM_PAINT:{
    PAINTSTRUCT ps;HDC dc=BeginPaint(h,&ps);
    static double pema;static int slow;
    if(!md)md=CreateCompatibleDC(dc);
    if(bw<W||bh<H){if(bm){SelectObject(md,ob);DeleteObject(bm);}bw=W+128;bh=H+128;bm=mkdib(dc,bw,bh);ob=SelectObject(md,bm);}
    {double t0=now();paint(md);double dtp=now()-t0;pema=pema*0.85+dtp*0.15;
     if(s_fx==2&&!lowq){if(pema>0.024&&now()-t_start>2.0)slow++;else slow=0;if(slow>30){lowq=1;setstatus(L"Efectos reducidos automáticamente para mejorar el rendimiento");}}}
    BitBlt(dc,ps.rcPaint.left,ps.rcPaint.top,ps.rcPaint.right-ps.rcPaint.left,ps.rcPaint.bottom-ps.rcPaint.top,md,ps.rcPaint.left,ps.rcPaint.top,SRCCOPY);
    EndPaint(h,&ps);return 0;}
  case WM_UI:rebuild();clampy();InvalidateRect(h,0,FALSE);kick();return 0;
  case WM_APP+3:for(int k=0;k<N;k++)if(isupd(&A[k])&&!A[k].busy){A[k].silent=1;doact(k,1);}return 0;
  case WM_APP+4:{int nu=cnt(2);
    if(nu==0)notified=0;
    else if(nu!=notified&&s_notify&&trayon&&!IsWindowVisible(h)){WCHAR msg[120];swprintf(msg,120,nu==1?L"Hay 1 actualización disponible":L"Hay %d actualizaciones disponibles",nu);tray_balloon(L"Luxkor Hub",msg);notified=nu;}
    return 0;}
  case WM_APP+5:{int i=(int)w;if(i<0||i>=N)return -1;WCHAR q[400];
    swprintf(q,400,L"%ls está abierta.\n\nSí = cerrarla y actualizar\nNo = actualizar sin cerrarla (se aplica al reiniciar la app)\nCancelar = no actualizar",A[i].dn);
    int r=MessageBoxW(h,q,L"Luxkor Hub",MB_YESNOCANCEL|MB_ICONQUESTION);return r==IDYES?1:r==IDNO?0:-1;}
  case WM_APP+6:{int i=(int)w;if(i<0||i>=N)return 0;WCHAR q[300];
    swprintf(q,300,L"%ls no se cierra.\n¿Quieres forzar el cierre? Se podrían perder datos sin guardar.",A[i].dn);
    return MessageBoxW(h,q,L"Luxkor Hub",MB_YESNO|MB_ICONWARNING)==IDYES?1:0;}
  case WM_APP+7:{
    int force=(int)w;if(!hubnew[0])return 0;
    if(IsWindowVisible(h)){if(modal==-1&&(force||(s_hubmode==0&&strcmp(hubprompted,hubnew)))){modal=-2;modal_t0=now();snprintf(hubprompted,40,"%s",hubnew);kick();}}
    else if(s_notify&&trayon&&strcmp(hubprompted,hubnew)){tray_balloon(L"Luxkor Hub",L"Hay una versión nueva de Luxkor Hub. Ábrelo para actualizar.");snprintf(hubprompted,40,"%s",hubnew);}
    InvalidateRect(h,0,FALSE);return 0;}
  case WM_APP+10:
    if(l==WM_LBUTTONUP||l==WM_LBUTTONDBLCLK)win_show();
    else if(l==WM_RBUTTONUP){
      POINT pt;GetCursorPos(&pt);HMENU pm=CreatePopupMenu();
      AppendMenuW(pm,MF_STRING,1,L"Abrir Luxkor Hub");AppendMenuW(pm,MF_STRING,2,L"Buscar actualizaciones");AppendMenuW(pm,MF_SEPARATOR,0,0);AppendMenuW(pm,MF_STRING,3,L"Salir");
      SetForegroundWindow(h);int c=TrackPopupMenu(pm,TPM_RIGHTBUTTON|TPM_RETURNCMD,pt.x,pt.y,0,h,NULL);DestroyMenu(pm);PostMessage(h,WM_NULL,0,0);
      if(c==1)win_show();else if(c==2){if(!loading){loading=1;t_list=now();CreateThread(0,0,loader,0,0,0);}}else if(c==3){quitting=1;DestroyWindow(h);}
    }
    return 0;
  case WM_APP+11:win_show();return 0;
  case WM_CLOSE:
    if(s_tray&&!quitting){static int tipped;win_hide();if(s_notify&&!tipped){tipped=1;tray_balloon(L"Luxkor Hub",L"Sigue ejecutándose en la bandeja. Haz clic en el icono para abrirlo.");}return 0;}
    break;
  case WM_MOUSEWHEEL:if(modal!=-1)return 0;menuclose();ty-=(float)GET_WHEEL_DELTA_WPARAM(w)/120*S(90);clampy();sb_t=now();kick();return 0;
  case WM_TIMER:
    if(w==3){if(!IsWindowVisible(h)||!step()){KillTimer(h,3);ticking=0;}InvalidateRect(h,0,FALSE);}
    else if(w==6){if(IsWindowVisible(h)&&!IsIconic(h))refresh_running();}
    else if(w==4){if(!loading){loading=1;t_list=now();CreateThread(0,0,loader,0,0,0);}if(s_hubchk&&strcmp(HUB_VER,"dev"))CreateThread(0,0,hubcheck,0,0,0);}
    else if(w==5){caret=!caret;InvalidateRect(h,0,FALSE);}
    return 0;
  case WM_CHAR:
    if(focus&&modal==-1){
      WCHAR*buf=focus==1?qb:tkb;int*len=focus==1?&qn:&tn;int mx=focus==1?126:198;
      if(w==8){if(*len>0)buf[--(*len)]=0;}
      else if(w==13||w==27){if(w==27&&focus==1){*len=0;buf[0]=0;rebuild();}setfocus(h,0);}
      else if(w==22){if(OpenClipboard(h)){HANDLE hd=GetClipboardData(CF_UNICODETEXT);if(hd){WCHAR*src=(WCHAR*)GlobalLock(hd);if(src){for(;*src&&*len<mx;src++)if(*src>=32)buf[(*len)++]=*src;buf[*len]=0;GlobalUnlock(hd);}}CloseClipboard();}}
      else if(w>=32&&*len<mx){buf[(*len)++]=(WCHAR)w;buf[*len]=0;}
      caret=1;
      if(focus==1){rebuild();sy=ty=0;t_list=now();clampy();}
      else if(focus==2){WideCharToMultiByte(CP_UTF8,0,tkb,-1,token,200,0,0);settings_save();}
      InvalidateRect(h,0,FALSE);kick();return 0;
    }
    break;
  case WM_LBUTTONDOWN:{
    int x=(short)LOWORD(l),y=(short)HIWORD(l),a,i=hit(x,y,&a),n=navhit(x,y);
    if(modal!=-1){
      RECT mr=modalrc();POINT pt={x,y};
      if(modal==-2){RECT nb=mnow(),lt=mlater();if(!hubbusy){if(PtInRect(&nb,pt))hub_start_update();else if(PtInRect(&lt,pt)||!PtInRect(&mr,pt))modal=-1;}}
      else{RECT cl=mclose();if(PtInRect(&cl,pt)||!PtInRect(&mr,pt))modal=-1;}
      InvalidateRect(h,0,FALSE);kick();return 0;}
    if(menui>=0){int k=menuhit(x,y),mi=menui,ma=k>=0?mact[k]:0;menuclose();if(ma)doact(mi,ma);InvalidateRect(h,0,FALSE);kick();return 0;}
    if(i==-4)setfocus(h,1);else if(i<=-100&&a==31)setfocus(h,2);else setfocus(h,0);
    if(n>=0){if(n!=nav){nav=n;rebuild();sy=ty=0;t_list=t_nav=now();}}
    else if(i==-4||(i<=-100&&a==31)){}
    else if(i<=-2||i>=0){pr_on=1;pr_i=i;pr_a=a;rip_i=i;rip_a=a;rip_t0=now();rip_x=x;rip_y=y;SetCapture(h);}
    else if(x>=W-S(16)&&y>ctop()&&y<H-S(FOOT)&&maxs()>0){drag=1;SetCapture(h);scrollto(y);}
    InvalidateRect(h,0,FALSE);kick();return 0;}
  case WM_LBUTTONUP:{
    int x=(short)LOWORD(l),y=(short)HIWORD(l),a=0;
    if(drag){drag=0;ReleaseCapture();}
    else if(pr_on){
      int i=hit(x,y,&a),ok=(i==pr_i&&a==pr_a),pi=pr_i;pr_on=0;ReleaseCapture();
      if(ok){
        if(pi==-2){if(!loading){loading=1;t_list=now();CreateThread(0,0,loader,0,0,0);}}
        else if(pi==-3){for(int k=0;k<N;k++)if(isupd(&A[k])&&!A[k].busy){A[k].silent=1;doact(k,1);}}
        else if(pi==-5){sortm=(sortm+1)%3;settings_save();rebuild();sy=ty=0;t_list=now();clampy();}
        else if(pi==-6){qn=0;qb[0]=0;rebuild();sy=ty=0;t_list=now();clampy();}
        else if(pi==-7)hub_start_update();
        else if(pi<=-100)setact(-100-pi,a);
        else doact(pi,a);
      }
    }
    InvalidateRect(h,0,FALSE);kick();return 0;}
  case WM_MOUSEMOVE:{
    int x=(short)LOWORD(l),y=(short)HIWORD(l),a,c=-1;
    mxp=x;myp=y;
    if(modal!=-1)return 0;
    if(menui>=0){int k=menuhit(x,y);if(k!=mhv){mhv=k;InvalidateRect(h,0,FALSE);}return 0;}
    if(drag){scrollto(y);return 0;}
    TRACKMOUSEEVENT te={sizeof te,TME_LEAVE,h,0};TrackMouseEvent(&te);
    int i=hit(x,y,&a),n=navhit(x,y);
    if(x>=W-S(26)&&y>ctop()&&y<H-S(FOOT)&&maxs()>0){sb_t=now();kick();}
    if(y>=ctop()&&y<H-S(FOOT)){POINT p={x,y};for(int k=0;k<nv;k++){RECT r=cardrc(k);if(PtInRect(&r,p))c=vis[k];}}
    if(c!=hvc&&c>=0){smx=(float)x;smy=(float)y;}
    if(i!=hvi||a!=hva||c!=hvc||n!=hvn){hvi=i;hva=a;hvc=c;hvn=n;InvalidateRect(h,0,FALSE);kick();}
    else if(c>=0)kick();
    return 0;}
  case WM_MOUSELEAVE:hvc=-1;hvi=-1;hvn=-1;hva=0;InvalidateRect(h,0,FALSE);kick();return 0;
  case WM_SETCURSOR:
    if(LOWORD(l)==HTCLIENT){
      LPCWSTR cu=IDC_ARROW;
      if(modal!=-1)cu=IDC_ARROW;
      else if(menui>=0){if(mhv>=0)cu=IDC_HAND;}
      else if(hvi==-4||(hvi<=-100&&hva==31))cu=IDC_IBEAM;
      else if(hvi!=-1||hvn!=-1)cu=IDC_HAND;
      SetCursor(LoadCursor(0,cu));return TRUE;}
    break;
  case WM_APP+2:{
    int i=(int)w;if(i<0||i>=N)return 0;WCHAR q[240];
    swprintf(q,240,L"No he encontrado %ls en este equipo.\n¿Quieres seleccionar el .exe manualmente?",A[i].dn);
    if(MessageBoxW(h,q,L"Luxkor Hub",MB_YESNO|MB_ICONQUESTION)==IDYES){
      WCHAR fn[MAX_PATH]=L"";OPENFILENAMEW o;memset(&o,0,sizeof o);o.lStructSize=sizeof o;o.hwndOwner=h;
      o.lpstrFilter=L"Programas (*.exe)\0*.exe\0";o.lpstrFile=fn;o.nMaxFile=MAX_PATH;o.lpstrTitle=L"Selecciona el .exe";
      o.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR;
      if(GetOpenFileNameW(&o)){linkapp(i,fn);setstatus(L"App vinculada");}
    }
    rebuild();InvalidateRect(h,0,FALSE);kick();return 0;}
  case WM_KEYDOWN:
    if(w==VK_ESCAPE){if(modal!=-1){if(!hubbusy)modal=-1;}else if(menui>=0)menuclose();InvalidateRect(h,0,FALSE);kick();}
    return 0;
  case WM_KILLFOCUS:pr_on=0;setfocus(h,0);if(menui>=0){menuclose();InvalidateRect(h,0,FALSE);}return 0;
  case WM_DESTROY:tray_del();PostQuitMessage(0);return 0;
  }
  return DefWindowProc(h,m,w,l);
}

int WINAPI WinMain(HINSTANCE hi,HINSTANCE hp,LPSTR cl,int sh){
  hmx=CreateMutexW(NULL,TRUE,L"Local\\LuxkorHub_Single");
  if(GetLastError()==ERROR_ALREADY_EXISTS){HWND ex=FindWindowW(L"LuxkorHub",NULL);if(ex)PostMessageW(ex,WM_APP+11,0,0);return 0;}
  HDC sd=GetDC(0);dpi=GetDeviceCaps(sd,LOGPIXELSX);ReleaseDC(0,sd);
  timeBeginPeriod(1);CoInitialize(0);
  settings_load();
  {WCHAR self[MAX_PATH],old[MAX_PATH];GetModuleFileNameW(0,self,MAX_PATH);swprintf(old,MAX_PATH,L"%ls.old",self);DeleteFileW(old);}
  if(s_autostart)autostart_apply();
  MultiByteToWideChar(CP_UTF8,0,token,-1,tkb,200);tn=(int)wcslen(tkb);
  cache_load();
  ULONG_PTR tok;GSI gi={1,0,0,0};GdiplusStartup(&tok,&gi,0);loadlogo(hi);spr_init();
#define F(px,wt) CreateFontW(-S(px),0,0,0,wt,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI")
  fT=F(24,FW_BOLD);fL=F(19,FW_BOLD);fN=F(16,FW_SEMIBOLD);fS=F(13,FW_NORMAL);fB=F(13,FW_SEMIBOLD);fI=F(22,FW_BOLD);fM=F(14,FW_NORMAL);
  bBg=CreateSolidBrush(CO(K_BG));bSd=CreateSolidBrush(CO(K_SIDE));bLn=CreateSolidBrush(CO(K_LINE));
  WNDCLASSW wc;memset(&wc,0,sizeof wc);wc.style=CS_HREDRAW|CS_VREDRAW;wc.lpfnWndProc=WP;wc.hInstance=hi;
  wc.hCursor=LoadCursor(0,IDC_ARROW);wc.hIcon=LoadIcon(hi,MAKEINTRESOURCE(1));wc.lpszClassName=L"LuxkorHub";RegisterClassW(&wc);
  t_list=t_nav=t_start=now();
  rebuild();navy=(float)navitem(0).top;
  int hidden=(s_tray&&s_starthidden&&wcsstr(GetCommandLineW(),L"--tray"))?1:0;
  hw=CreateWindowExW(0,L"LuxkorHub",L"Luxkor Hub",WS_OVERLAPPEDWINDOW|(hidden?0:WS_VISIBLE),CW_USEDEFAULT,CW_USEDEFAULT,S(1060),S(680),0,0,hi,0);
  if(hidden)tray_add();else SetTimer(hw,6,3000,0);
  if(s_autocheck||N==0){loading=1;CreateThread(0,0,loader,0,0,0);}
  if(s_hubchk&&strcmp(HUB_VER,"dev"))CreateThread(0,0,hubcheck,0,0,0);
  if(s_hourly)SetTimer(hw,4,3600000,0);
  if(!hidden){refresh_running();kick();}
  MSG ms;while(GetMessage(&ms,0,0,0)){TranslateMessage(&ms);DispatchMessage(&ms);}
  return 0;
}
