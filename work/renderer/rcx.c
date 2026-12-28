#define COBJMACROS
#define INITGUID
#include <windows.h>
#include <d3d8.h>
#include <stdio.h>
#include <stdarg.h>
#include <math.h>
#include <string.h>
#include <stdlib.h>
#define CALL(r,f,...) ((r)->lpVtbl->f((r),##__VA_ARGS__))
#include "pause.h"
#include "dirt.h"
#include "motor.h"
typedef struct {IDirect3D8 iface; IDirect3D8 *real; LONG refs;} Api;
typedef struct {
    IDirect3DDevice8 iface; IDirect3DDevice8 *real; LONG refs;
    Api *parent;
    unsigned w,h,rw,rh,tw,th;
    BOOL uhd,main,flat,uiViewport,anchor,classicMenu;
    int placement;
    BOOL lighting,lightHeld;
    DWORD currentFVF,skyDraws,shadowDraws,hazeDraws;
    PauseMenu pause;
    CarDirt dirt;
    MotorAudio audio;
    BOOL liveCar,tracked;
    float lastX,lastZ;
    D3DVIEWPORT8 normalVP;
    IDirect3DTexture8 *hdr;
    IDirect3DSurface8 *scene,*depth,*back,*backz;
    DWORD frame,calls,draws,ui,world,textureCount,project,frameTrace;
    DWORD minFilt;
    BYTE *scratch;
    size_t size;
    D3DMATRIX projection;
    struct Verge *verge;
} Dev;
#include "dispatch.h"
#define FREECOM(x) do{if(x){CALL(x,Release);(x)=NULL;}}while(0)
static FILE *logfile;
static BOOL debug;
static void trace(const char *fmt,...){
    if(!logfile)return;
    va_list ap;va_start(ap,fmt);vfprintf(logfile,fmt,ap);va_end(ap);
    fputc('\n',logfile);fflush(logfile);
}
#ifdef RCX_CONTROLS
#include "controls.h"
#endif
#ifdef RCX_GEORGIA
static IDirect3DBaseTexture8 *geTexture(Dev*,IDirect3DBaseTexture8*);
#endif
#ifndef FIELD
#define FIELD(address) (*(volatile int*)(uintptr_t)(address))
#endif
#include "verge.h"
#include "drive.h"
// Both language loaders reserve 1002 pointers for at most 992 strings.
// Keep the original localized units and four surrounding spec lines. The
// extra slots are uninitialized, so fill all five before publishing the ID.
// Rebuild on language changes without altering the donor's strings.
static void imprezaSpecs(volatile DWORD *id,const char **text){
    enum { donor=750, extra=997 };
    static char power[32];
    if(!text || !text[donor] || !text[donor+1] || !text[donor+2] ||
       !text[donor+3] || !text[donor+4] || strncmp(text[donor+2],"300 ",4)){
        *id=donor;
        return;
    }
    const char *label=text[donor+2];
    size_t n=strlen(label);
    if(n>=sizeof(power)){*id=donor;return;}
    memcpy(power,label,n+1);
    power[1]='2';
    for(int k=0;k<5;k++)text[extra+k]=(k==2)?power:text[donor+k];
    *id=extra;
}

// The menu tests the saved availability flag separately from archive
// discovery. Stock progression never awards the extra car. Only enable
// slot 28 in launchers with the extended table and its own save file.
static void imprezaAvailable(void){
    static volatile DWORD *available,*specs;
    static BOOL checked;
    if(!checked){
        checked=TRUE;
        const BYTE *exe=(const BYTE*)GetModuleHandleW(NULL);
        if((uintptr_t)exe!=0x400000)return;
        const IMAGE_NT_HEADERS *pe=(const IMAGE_NT_HEADERS*)(exe+((const IMAGE_DOS_HEADER*)exe)->e_lfanew);
        unsigned table=RCX_ADDR(0x2c0000,0x2a5000);
        if(pe->OptionalHeader.SizeOfImage!=table+0x6000 ||
           FIELD(RCX_ADDR(0x4776b2,0x476bb2))!=(int)(0x400000+table) ||
           memcmp(exe+RCX_ADDR(0xb4568,0xa3d70),"Global04.dat",13) ||
           memcmp(exe+table+0x4f20,"subaru impreza04",17) ||
           memcmp(exe+RCX_ADDR(0x51590,0x508c0),RCX_ADDR("\xb8\xe0\x93\x6b\x00\xc3","\xb8\xc0\xf2\x69\x00\xc3"),6))return;
        available=(volatile DWORD*)(uintptr_t)(RCX_ADDR(0x6b93e0,0x69f2c0)+0xf8+28*4);
        // Only use the spare string slots on the tuned car and a known
        // language table allocation. Older 300 bhp previews stay intact.
        const BYTE *alloc=exe+RCX_ADDR(0x47b50,0x469ea);
        if(alloc[0]==RCX_ADDR(0xb9,0x68) && FIELD(alloc+1)==1002*4 &&
           alloc[10]==0xa3 && FIELD(alloc+11)==RCX_ADDR(0x6b9a10,0x69f8f0) &&
           FIELD(exe+table+0x5070)==750 &&
           *(const float*)(exe+table+28*696+0x28)==1.28f)
            specs=(volatile DWORD*)(uintptr_t)(0x400000+table+0x5070);
    }
    if(specs)imprezaSpecs(specs,*(const char ***)RCX_ADDR(0x6b9a10,0x69f8f0));
    if(available && !*available){
        *available=1;
        trace("Garage: Impreza STI '04 available in WRC (slot 28)");
    }
}

static void setup(Dev* d,D3DPRESENT_PARAMETERS *pp);
static void drop(Dev *d);
#ifdef RCX_GEORGIA
static void geRelease(void);
#endif
__declspec(dllexport) IDirect3D8 * WINAPI CreateRally8(UINT sdk){
#ifdef RCX_CONTROLS
    // The launcher shares its existing RCX entry point with the input
    // callback. The game uses SDK 120 and the mod reserves -1 for a poll.
    if(sdk==UINT_MAX){padPoll();return NULL;}
#endif
    IDirect3D8 *real=Direct3DCreate8(sdk);
    if(!real)return NULL;
    Api *o=calloc(1,sizeof(Api));
    if(!o){CALL(real,Release);return NULL;}
    o->iface.lpVtbl=&api_methods;o->real=real;o->refs=1;
    debug=GetFileAttributesA("RCX-Trace.txt")!=INVALID_FILE_ATTRIBUTES;
    if(!logfile)logfile=fopen("RCX-Graphics.log","w");
    trace("RCX Graphics 3.4.0 / Direct3D device API %u",sdk);
#ifdef RCX_CONTROLS
    padInit();
#endif
    return &o->iface;
}
static ULONG WINAPI api_AddRef(IDirect3D8 *self){return InterlockedIncrement(&((Api*)self)->refs);}
static ULONG WINAPI api_Release(IDirect3D8 *self){
    Api *o=(Api*)self; LONG n=InterlockedDecrement(&o->refs);
    if(!n){FREECOM(o->real);free(o);}return n;
}
static HRESULT WINAPI api_QueryInterface(IDirect3D8 *self,REFIID riid,void **out){
    if(!out)return E_POINTER;
    *out=NULL;
    if(IsEqualIID(riid,&IID_IDirect3D8)||IsEqualIID(riid,&IID_IUnknown)){
        *out=self;api_AddRef(self);return S_OK;
    }
    return E_NOINTERFACE;
}
static HRESULT WINAPI api_CreateDevice(IDirect3D8 *self,UINT adapter,D3DDEVTYPE type,HWND win,DWORD behavior,D3DPRESENT_PARAMETERS *pp,IDirect3DDevice8 **out){
    Api *o=(Api*)self;
    IDirect3DDevice8 *r=NULL;
    if(!out||!pp)return D3DERR_INVALIDCALL;
    *out=NULL;
    trace("Requested %ux%u format %d z %d flags %lx mode %d",pp->BackBufferWidth,pp->BackBufferHeight,pp->BackBufferFormat,pp->AutoDepthStencilFormat,behavior,pp->Windowed);
    HRESULT hr=CALL(o->real,CreateDevice,adapter,type,win,behavior,pp,&r);
    if(FAILED(hr)){trace("CreateDevice: %08lx",hr);return hr;}
    Dev *d=calloc(1,sizeof(Dev));
    if(!d){CALL(r,Release);return E_OUTOFMEMORY;}
    d->iface.lpVtbl=&dev_methods;d->real=r;d->parent=o;api_AddRef(self);d->refs=1;
    d->anchor=GetPrivateProfileIntA("Interface","CornerHUD",0,".\\RCX-Graphics.ini")!=0;
    d->classicMenu=GetPrivateProfileIntA("Interface","ClassicMenu",0,".\\RCX-Graphics.ini")!=0;
    d->lighting=GetPrivateProfileIntA("Lighting","Enabled",1,".\\RCX-Graphics.ini")!=0;
    setup(d,pp);*out=&d->iface;return hr;
}
static ULONG WINAPI dev_AddRef(IDirect3DDevice8 *self){return InterlockedIncrement(&((Dev*)self)->refs);}
static ULONG WINAPI dev_Release(IDirect3DDevice8 *self){
    Dev*d=(Dev*)self; LONG n=InterlockedDecrement(&d->refs);
    if(!n){drop(d); FREECOM(d->real);api_Release(&d->parent->iface);free(d->scratch);free(d);}return n;
}
static HRESULT WINAPI dev_QueryInterface(IDirect3DDevice8 *self,REFIID riid,void **out){
    if(!out)return E_POINTER;
    *out=NULL;
    if(IsEqualIID(riid,&IID_IDirect3DDevice8)||IsEqualIID(riid,&IID_IUnknown)){
        *out=self;dev_AddRef(self);return S_OK;
    }return E_NOINTERFACE;
}
static HRESULT WINAPI dev_GetDirect3D(IDirect3DDevice8 *self,IDirect3D8 **out){
    if(!out)return D3DERR_INVALIDCALL;
    Dev*d=(Dev*)self;*out=&d->parent->iface;api_AddRef(*out);return S_OK;
}
static void drop(Dev *d){
#ifdef RCX_CONTROLS
    padRumbleStop();
#endif
    motorDrop(&d->audio);
#ifdef RCX_GEORGIA
    geRelease();
#endif
    releaseVerge(d);
    if(d->back)CALL(d->real,SetRenderTarget,d->back,d->backz);
    FREECOM(d->scene);FREECOM(d->depth);FREECOM(d->hdr);FREECOM(d->back);FREECOM(d->backz);
    d->main=TRUE;d->uhd=FALSE;
}
static void setup(Dev *d,D3DPRESENT_PARAMETERS *pp){
    IDirect3DDevice8 *r=d->real;
    initVerge(d);
    pauseInit(&d->pause);
    dirtInit(&d->dirt);
    motorInit(&d->audio);
    d->liveCar=driveLayout();
    d->tracked=FALSE;
    trace("Driving: %s, car dirt %d, exhaust %.0f%%, turbo %.0f%%",d->liveCar?"vehicle telemetry":"terrain only",
          d->dirt.enabled,d->audio.exhaust*100,d->audio.turbo*100);
    d->uiViewport=d->flat=FALSE;
    d->main=TRUE;d->w=d->rw=pp->BackBufferWidth;d->h=d->rh=pp->BackBufferHeight;
    D3DCAPS8 caps={0};CALL(r,GetDeviceCaps,&caps);
    d->minFilt=(caps.TextureFilterCaps & D3DPTFILTERCAPS_MINFANISOTROPIC)?min(caps.MaxAnisotropy,16):0;
    trace("Display %ux%u, max texture %lu x %lu, anisotropy %lu",d->w,d->h,caps.MaxTextureWidth,caps.MaxTextureHeight,d->minFilt);
    char path[MAX_PATH]={0};GetModuleFileNameA(NULL,path,MAX_PATH-1);
    char *exe=strrchr(path,'\\');exe=exe?exe+1:path;
    if(_stricmp(exe,"Rally4K.exe")!=0||d->w<1024||d->h<720)return;
    HRESULT hr=CALL(r,GetRenderTarget,&d->back);
    if(FAILED(hr))goto fail;
    CALL(r,GetDepthStencilSurface,&d->backz);
    D3DSURFACE_DESC info;
    hr=CALL(d->back,GetDesc,&info);if(FAILED(hr))goto fail;
    d->tw=3840;d->th=2160;
    hr=CALL(r,CreateTexture,d->tw,d->th,1,D3DUSAGE_RENDERTARGET,info.Format,D3DPOOL_DEFAULT,&d->hdr);
    if(FAILED(hr)){
        d->tw=d->th=4096;
        hr=CALL(r,CreateTexture,d->tw,d->th,1,D3DUSAGE_RENDERTARGET,info.Format,D3DPOOL_DEFAULT,&d->hdr);
    }
    if(FAILED(hr))goto fail;
    hr=CALL(d->hdr,GetSurfaceLevel,0,&d->scene);if(FAILED(hr))goto fail;
    D3DFORMAT z=pp->AutoDepthStencilFormat;
    if(d->backz && SUCCEEDED(CALL(d->backz,GetDesc,&info)))z=info.Format;
    if(!z)z=D3DFMT_D24S8;
    hr=CALL(r,CreateDepthStencilSurface,d->tw,d->th,z,D3DMULTISAMPLE_NONE,&d->depth);
    if(FAILED(hr))goto fail;
    hr=CALL(r,SetRenderTarget,d->scene,d->depth);if(FAILED(hr))goto fail;
    D3DVIEWPORT8 vp={0,0,3840,2160,0.0f,1.0f};
    hr=CALL(r,SetViewport,&vp);if(FAILED(hr))goto fail;
    d->uhd=TRUE;d->rw=3840;d->rh=2160;
    trace("Active 3840 x 2160 frame, texture %ux%u",d->tw,d->th);return;
fail:
    trace("4K initialization failed: %08lx",hr);
    drop(d);
}
static HRESULT WINAPI dev_Reset(IDirect3DDevice8 *self,D3DPRESENT_PARAMETERS *pp){
    Dev*d=(Dev*)self;drop(d);
    HRESULT hr=CALL(d->real,Reset,pp);
    if(SUCCEEDED(hr))setup(d,pp);
    return hr;
}
static HRESULT WINAPI dev_GetBackBuffer(IDirect3DDevice8 *self,UINT i,D3DBACKBUFFER_TYPE t,IDirect3DSurface8 **out){
    Dev*d=(Dev*)self;
    if(d->uhd&&i==0&&out){*out=d->scene;CALL(*out,AddRef);return S_OK;}
    return CALL(d->real,GetBackBuffer,i,t,out);
}
static HRESULT WINAPI dev_SetRenderTarget(IDirect3DDevice8 *self,IDirect3DSurface8 *rt, IDirect3DSurface8 *zs){
    Dev*d=(Dev*)self;D3DSURFACE_DESC sd={0};
    if(rt)CALL(rt,GetDesc,&sd);
    if(d->uhd && rt==d->back){rt=d->scene;zs=d->depth;}
    HRESULT hr=CALL(d->real,SetRenderTarget,rt,zs);
    if(SUCCEEDED(hr)&&rt){d->uiViewport=FALSE;d->main=d->uhd?(rt==d->scene):(sd.Width==d->w && sd.Height==d->h);}
    return hr;
}
static HRESULT WINAPI dev_SetViewport(IDirect3DDevice8 *self,const D3DVIEWPORT8 *v){
    Dev*d=(Dev*)self;
    d->uiViewport=FALSE;
    if(v&&d->main&&d->uhd&&v->Width<=d->w&&v->Height<=d->h){
        D3DVIEWPORT8 c=*v;
        c.X=MulDiv(v->X,d->rw,d->w);c.Y=MulDiv(v->Y,d->rh,d->h);
        c.Width=MulDiv(v->Width,d->rw,d->w);c.Height=MulDiv(v->Height,d->rh,d->h);
        return CALL(d->real,SetViewport,&c);
    }
    return CALL(d->real,SetViewport,v);
}
static HRESULT WINAPI dev_GetViewport(IDirect3DDevice8 *self,D3DVIEWPORT8 *v){
    Dev*d=(Dev*)self;HRESULT hr=CALL(d->real,GetViewport,v);
    if(SUCCEEDED(hr)&&d->uiViewport)*v=d->normalVP;
    if(SUCCEEDED(hr)&&d->main&&d->uhd){
        v->X=MulDiv(v->X,d->w,d->rw);v->Y=MulDiv(v->Y,d->h,d->rh);
        v->Width=MulDiv(v->Width,d->w,d->rw);v->Height=MulDiv(v->Height,d->h,d->rh);
    }return hr;
}
// A number of menu panels have their own Direct3D viewport. Both edges
// must use the same transform as the surrounding full-screen artwork.
static BOOL fitMenuRect(D3DVIEWPORT8 *v, UINT rw, UINT rh, BOOL panels){
    if(!rw || !rh || !v->Width || !v->Height || rw*3<=rh*4)return FALSE;
    if(v->X>=rw || v->Y>=rh || v->Width>rw-v->X || v->Height>rh-v->Y)return FALSE;
    if(!panels && (v->Width!=rw || v->Height!=rh))return FALSE;
    UINT frame=rh*4/3, pad=(rw-frame)/2;
    UINT left=MulDiv(v->X,frame,rw), right=MulDiv(v->X+v->Width,frame,rw);
    v->X=pad+min(frame-1,left);
    v->Width=right>left ? right-left : 1;
    return TRUE;
}
static void uiViewport(Dev*d, BOOL on){
    if(!d->main||d->uiViewport==on)return;
    if(on){
        if(FAILED(CALL(d->real,GetViewport,&d->normalVP)))return;
        D3DVIEWPORT8 v=d->normalVP;
        if(!fitMenuRect(&v,d->rw,d->rh,d->classicMenu && d->world<=65))return;
        if(SUCCEEDED(CALL(d->real,SetViewport,&v))){
            d->uiViewport=TRUE;d->placement=0;
            if(debug && d->normalVP.Width!=d->rw && d->frame%250==0 && d->frame<150000){
                D3DVIEWPORT8 out={0};
                if(SUCCEEDED(CALL(d->real,GetViewport,&out)))
                    trace("Panel x=%lu..%lu -> %lu..%lu y=%lu..%lu",d->normalVP.X,d->normalVP.X+d->normalVP.Width,out.X,out.X+out.Width,out.Y,out.Y+out.Height);
            }
        }
    }else{
        CALL(d->real,SetViewport,&d->normalVP);d->uiViewport=FALSE;
    }
}
static HRESULT WINAPI dev_SetTransform(IDirect3DDevice8 *self,D3DTRANSFORMSTATETYPE state,const D3DMATRIX *m){
    Dev*d=(Dev*)self;
    if(state==D3DTS_PROJECTION&&m){
        d->projection=*m;
        d->flat=(fabsf(m->_44-1.0f)<.001f&&fabsf(m->_34)<.001f&&fabsf(m->_11-1.0f)<.001f&&fabsf(m->_22-1.0f)<.001f);
        if(!d->flat)uiViewport(d,FALSE);
        if(debug&&d->project++<15)trace("Projection %.5f %.5f %.4f %.4f",m->_11,m->_22,m->_34,m->_44);
    }
    return CALL(d->real,SetTransform,state,m);
}
static HRESULT WINAPI dev_SetTextureStageState(IDirect3DDevice8 *self,DWORD stage,D3DTEXTURESTAGESTATETYPE type,DWORD value){
    Dev*d=(Dev*)self;
    if(stage==0 && type==D3DTSS_MINFILTER && value==D3DTEXF_LINEAR && d->minFilt>=2){
        CALL(d->real,SetTextureStageState,stage,D3DTSS_MAXANISOTROPY,d->minFilt);
        value=D3DTEXF_ANISOTROPIC;
    }
    return CALL(d->real,SetTextureStageState,stage,type,value);
}
#include "draw.h"
#include "present.h"
#undef FIELD
