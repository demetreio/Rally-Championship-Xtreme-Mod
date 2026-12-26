// Run from the Data folder of a Georgian Rally test profile. The Direct3D
// window is never presented. Only the menu selection fields are simulated.
#define CHECK(expr) do { if(!(expr)){fprintf(stderr,"%s failed at line %d\n",#expr,__LINE__);exit(1);} } while(0)
#include "renderer/rcx.c"

// Keep test variables distinct from the renderer's local variables.
static int testScreen=0x51,testCountry=2,testSlot=0;
static struct { BOOL enabled; IDirect3DTexture8 *poster[3]; DWORD attempted,panels; } ge;
#define FIELD(address) ((address)==0x61e9dc?testScreen:(address)==0x68ce70?testCountry:testSlot)
#include "renderer/georgia_art.h"
#undef FIELD
#define OK(call) do { HRESULT hr=(call); if(FAILED(hr)){fprintf(stderr,"%s: %08lx\n",#call,hr);exit(1);} } while(0)

static void checkTexture(Dev *d, const char *path,int expected){
    FILE *f=fopen(path,"rb");CHECK(f);
    DWORD header[6];
    CHECK(fread(header,sizeof(DWORD),6,f)==6 && header[4]==21 && header[5]>=3);
    for(int lod=0;lod<3;lod++){
        UINT w=header[2]>>lod,h=header[3]>>lod;
        IDirect3DTexture8 *t=NULL;
        OK(CALL(d->real,CreateTexture,w,h,1,0,D3DFMT_A8R8G8B8,D3DPOOL_MANAGED,&t));
        D3DLOCKED_RECT b;
        OK(CALL(t,LockRect,0,&b,NULL,0));
        for(UINT row=0;row<h;row++)
            CHECK(fread((BYTE*)b.pBits+row*b.Pitch,4,w,f)==w);
        OK(CALL(t,UnlockRect,0));
        IDirect3DBaseTexture8 *base=(IDirect3DBaseTexture8*)t;
        for(int pass=0;pass<2;pass++){
            for(testSlot=0;testSlot<4;testSlot++)
                CHECK(!geIntro() && geTexture(d,base)==base);
            CHECK(geIntro());
            IDirect3DBaseTexture8 *s=geTexture(d,base);
            if(expected<0)CHECK(s==base);
            else CHECK(s && s!=base && s==(IDirect3DBaseTexture8*)ge.poster[expected]);
            testCountry=3;
            CHECK(!geIntro() && geTexture(d,base)==base);
            testCountry=2;
            testScreen=4;
            CHECK(!geIntro() && geTexture(d,base)==base);
            testScreen=0x51;
        }
        FREECOM(t);
    }
    fclose(f);
}

static void checkDraw(Dev *d,UINT w,UINT h){
    IDirect3DDevice8 *r=d->real;
    IDirect3DSurface8 *dst=NULL,*before=NULL;
    OK(CALL(r,GetRenderTarget,&before));
    OK(CALL(r,CreateRenderTarget,w,h,D3DFMT_X8R8G8B8,D3DMULTISAMPLE_NONE,TRUE,&dst));
    OK(CALL(r,SetRenderTarget,dst,NULL));
    d->rw=w;d->rh=h;
    D3DVIEWPORT8 vp={0,0,w,h,0,1};
    OK(CALL(r,SetViewport,&vp));
    OK(CALL(r,Clear,0,NULL,D3DCLEAR_TARGET,0xfffe01fd,1.f,0));
    OK(CALL(r,BeginScene));
    OK(CALL(r,SetVertexShader,D3DFVF_XYZRHW|D3DFVF_TEX1));
    OK(CALL(r,SetRenderState,D3DRS_ZENABLE,FALSE));
    OK(CALL(r,SetRenderState,D3DRS_CULLMODE,D3DCULL_NONE));
    OK(CALL(r,SetTextureStageState,0,D3DTSS_COLOROP,D3DTOP_SELECTARG1));
    OK(CALL(r,SetTextureStageState,0,D3DTSS_COLORARG1,D3DTA_TEXTURE));
    geStill(d,h*4.f/3);
    OK(CALL(r,EndScene));
    OK(CALL(r,SetRenderTarget,before,NULL));
    D3DLOCKED_RECT rect;
    OK(CALL(dst,LockRect,&rect,NULL,D3DLOCK_READONLY));
    unsigned painted[2]={0};
    for(UINT y=0;y<h;y++){
        DWORD *pixels=(DWORD*)((BYTE*)rect.pBits+y*rect.Pitch);
        for(UINT x=0;x<w;x++){
            float dx=fabsf((int)x+.5f-w*.5f)-h*256.f/600.f;
            float dy=max(h*164.f/600.f-y-.5f,y+.5f-h*435.f/600.f);
            BOOL draw=(pixels[x]&0xffffff)!=0xfe01fd;
            if(dx>1 || dy>1)CHECK(!draw);
            if(dx<-1 && dy<-1)CHECK(draw);
            painted[x>=w/2]+=draw;
        }
    }
    CHECK(painted[0]==painted[1] && painted[0]>100000);
    printf("%u x %u: painted %u pixels on each half, no seam or overflow.\n",w,h,painted[0]);
    OK(CALL(dst,UnlockRect));
    FREECOM(dst);FREECOM(before);
}
int main(void){
    HWND window=CreateWindowA("STATIC","Intro test",WS_POPUP,0,0,64,64,NULL,NULL,GetModuleHandleA(NULL),NULL);
    CHECK(window);
    IDirect3D8 *api=Direct3DCreate8(D3D_SDK_VERSION);CHECK(api);
    D3DDISPLAYMODE mode;
    OK(CALL(api,GetAdapterDisplayMode,D3DADAPTER_DEFAULT,&mode));
    D3DPRESENT_PARAMETERS pp={0};
    pp.Windowed=TRUE;pp.SwapEffect=D3DSWAPEFFECT_DISCARD;pp.hDeviceWindow=window;
    pp.BackBufferFormat=mode.Format;pp.BackBufferWidth=pp.BackBufferHeight=64;
    Dev d={0};
    OK(CALL(api,CreateDevice,0,D3DDEVTYPE_HAL,window,D3DCREATE_SOFTWARE_VERTEXPROCESSING,&pp,&d.real));
    ge.enabled=TRUE;
    checkTexture(&d,"FrontEnd\\stagescot 1.tex",0);
    checkTexture(&d,"FrontEnd\\stagescot 2.tex",1);
    checkTexture(&d,"FrontEnd\\Tracks\\RallyScotland.tex",2);
    checkTexture(&d,"FrontEnd\\stagewales 1.tex",-1);
    CHECK(ge.panels==7);
    puts("Passed original and cached bindings, 3 mip levels, Scotland, Georgia, Wales and race state.");
    checkDraw(&d,3440,1440);
    checkDraw(&d,3840,2160);
    for(int i=0;i<3;i++)FREECOM(ge.poster[i]);
    FREECOM(d.real);FREECOM(api);DestroyWindow(window);
    return 0;
}
