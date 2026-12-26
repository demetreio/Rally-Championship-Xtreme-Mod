// Real D3D8 fixed-function test. No game window, files or input needed.
#include <assert.h>
#include "renderer/rcx.c"
#define OK(expr) do{HRESULT hr=(expr); if(FAILED(hr)){fprintf(stderr,"%s: %08lx at line %d\n",#expr,hr,__LINE__);exit(1);}}while(0)

static unsigned sampleLight(IDirect3DSurface8 *surface,int x,int y){
    D3DLOCKED_RECT b;
    OK(CALL(surface,LockRect,&b,NULL,D3DLOCK_READONLY));
    unsigned color=*(DWORD*)((BYTE*)b.pBits+y*b.Pitch+4*x);
    OK(CALL(surface,UnlockRect));
    return (color>>8)&255;
}
static void checkLayer(IDirect3DDevice8 *r,IDirect3DSurface8 *target,Daylight *l,int layers,BOOL on){
    // Top-down camera, 15 metres above the test ground in Y-down space.
    D3DMATRIX m=l->world,p={0};
    p._11=1;p._22=2;p._33=1.01f;p._43=-1.01f;p._34=1;
    OK(CALL(r,SetTransform,D3DTS_PROJECTION,&p));
    OK(CALL(r,SetTransform,D3DTS_WORLD,&m));
    OK(CALL(r,SetVertexShader,D3DFVF_XYZ|D3DFVF_DIFFUSE|D3DFVF_TEX2));
    OK(CALL(r,SetRenderState,D3DRS_LIGHTING,FALSE));
    OK(CALL(r,SetRenderState,D3DRS_CULLMODE,D3DCULL_NONE));
    OK(CALL(r,SetRenderState,D3DRS_ZENABLE,FALSE));
    OK(CALL(r,SetRenderState,D3DRS_ZWRITEENABLE,TRUE));
    OK(CALL(r,SetRenderState,D3DRS_FOGENABLE,FALSE));
    for(int i=0;i<layers;i++){
        OK(CALL(r,SetTextureStageState,i,D3DTSS_COLOROP,D3DTOP_SELECTARG1));
        OK(CALL(r,SetTextureStageState,i,D3DTSS_COLORARG1,D3DTA_DIFFUSE));
    }
    OK(CALL(r,SetTextureStageState,layers,D3DTSS_COLOROP,D3DTOP_DISABLE));
    D3DMATRIX old;
    OK(CALL(r,GetTransform,D3DTS_TEXTURE0+layers,&old));
    DWORD before[5],stage[12];
    for(int i=0;i<5;i++)OK(CALL(r,GetRenderState,fogStates[i],before+i));
    for(int i=0;i<12;i++)OK(CALL(r,GetTextureStageState,layers,lightStates[i],stage+i));
    OK(CALL(r,Clear,0,NULL,D3DCLEAR_TARGET,0,1,0));
    OK(CALL(r,BeginScene));
    LightState saved={0};
    if(on){
        beginLight(r,l,&saved);
        assert(saved.slot==layers && saved.air);
    }
    struct Vertex{float x,y,z; DWORD tint;float uv[4];} v[4]={
        {25,0,87.5f,0xffeeeeee},{55,0,87.5f,0xffeeeeee},
        {25,0,72.5f,0xffeeeeee},{55,0,72.5f,0xffeeeeee}};
    OK(CALL(r,DrawPrimitiveUP,D3DPT_TRIANGLESTRIP,2,v,sizeof(*v)));
    endLight(r,&saved);
    OK(CALL(r,EndScene));
    DWORD value;
    for(int i=0;i<5;i++){
        OK(CALL(r,GetRenderState,fogStates[i],&value));
        assert(value==before[i]);
    }
    for(int i=0;i<12;i++){
        OK(CALL(r,GetTextureStageState,layers,lightStates[i],&value));
        assert(value==stage[i]);
    }
    D3DMATRIX after;
    OK(CALL(r,GetTransform,D3DTS_TEXTURE0+layers,&after));
    assert(!memcmp(&old,&after,sizeof(old)));
    IDirect3DBaseTexture8 *tex=NULL;
    OK(CALL(r,GetTexture,layers,&tex));assert(!tex);
    int centre=sampleLight(target,256,128),clear=sampleLight(target,60,80);
    printf("%d layers, lighting %d, trunk contact %d, open ground %d\n",layers,on,centre,clear);
    assert(clear>=212 && clear<=240);
    if(on)assert(centre>100 && centre+30<clear);
    else assert(centre==clear);
}
int main(void){
    HWND w=CreateWindowA("STATIC","Lighting test",WS_POPUP,0,0,64,64,NULL,NULL,GetModuleHandleA(NULL),NULL);
    IDirect3D8 *api=Direct3DCreate8(D3D_SDK_VERSION);assert(w && api);
    D3DDISPLAYMODE mode;
    OK(CALL(api,GetAdapterDisplayMode,D3DADAPTER_DEFAULT,&mode));
    D3DPRESENT_PARAMETERS pp={0};
    pp.Windowed=TRUE;pp.SwapEffect=D3DSWAPEFFECT_DISCARD;pp.hDeviceWindow=w;
    pp.BackBufferFormat=mode.Format;pp.BackBufferWidth=pp.BackBufferHeight=64;
    IDirect3DDevice8 *r=NULL;
    OK(CALL(api,CreateDevice,0,D3DDEVTYPE_HAL,w,D3DCREATE_SOFTWARE_VERTEXPROCESSING,&pp,&r));
    IDirect3DSurface8 *target=NULL;
    OK(CALL(r,CreateRenderTarget,512,256,D3DFMT_X8R8G8B8,D3DMULTISAMPLE_NONE,TRUE,&target));
    OK(CALL(r,SetRenderTarget,target,NULL));
    Daylight l={0};
    initDaylight(&l,r,FALSE);
    Plant tree={40,0,80,7,10,.4f,0xffffffff,0};
    Woodland woods={.count=1,.items=&tree};
    stageLight(&l,4);assert(!l.strength);
    stageLight(&l,14);assert(l.strength);
    l.world._11=l.world._23=l.world._32=l.world._44=1;
    l.world._41=-40;l.world._42=-80;l.world._43=15;
    l.ready=canopyMap(&l,&woods,r,14,40,80);
    printf("Texture stages %u, map %d\n",l.slots,l.ready);
    assert(l.ready);
    l.uv=canopyUV(&l.world,40-l.left,80-l.top);
    for(int layers=1;layers<=2;layers++){
        checkLayer(r,target,&l,layers,TRUE);
        checkLayer(r,target,&l,layers,FALSE);
    }
    LightState state={0};
    OK(CALL(r,SetRenderState,D3DRS_FOGENABLE,TRUE));
    OK(CALL(r,SetRenderState,D3DRS_FOGVERTEXMODE,D3DFOG_EXP));
    float density=.009f;
    DWORD bits;memcpy(&bits,&density,4);
    OK(CALL(r,SetRenderState,D3DRS_FOGDENSITY,bits));
    beginHaze(r,&l,&state);assert(!state.air);
    density=.0037f;memcpy(&bits,&density,4);
    OK(CALL(r,SetRenderState,D3DRS_FOGDENSITY,bits));
    beginHaze(r,&l,&state);assert(state.air);
    DWORD actual;OK(CALL(r,GetRenderState,D3DRS_FOGDENSITY,&actual));assert(actual<bits);
    endLight(r,&state);
    OK(CALL(r,GetRenderState,D3DRS_FOGDENSITY,&actual));assert(actual==bits);
    closeDaylight(&l);FREECOM(target);FREECOM(r);FREECOM(api);DestroyWindow(w);
    puts("Passed canopy projection, layer isolation, weather and restoration.");
    return 0;
}
