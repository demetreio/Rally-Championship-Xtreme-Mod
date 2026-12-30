typedef struct {float x,y,z,w,u,v;} Quad;
#ifdef RCX_LOCAL_SHOTS
#include "localshot.h"
#endif
#ifdef RCX_GEORGIA
#include "georgia.h"
#endif
static HRESULT resolveFrame(Dev*d){
    IDirect3DDevice8 *r=d->real;
    DWORD token=0;D3DVIEWPORT8 vp={0};
    HRESULT hr=CALL(r,GetViewport,&vp);if(FAILED(hr))return hr;
    hr=CALL(r,CreateStateBlock,D3DSBT_ALL,&token);if(FAILED(hr))return hr;
    hr=CALL(r,SetRenderTarget,d->back,NULL);
    if(FAILED(hr))goto done;
    D3DVIEWPORT8 screen={0,0,d->w,d->h,0,1};CALL(r,SetViewport,&screen);
    CALL(r,Clear,0,NULL,D3DCLEAR_TARGET,0xff000000,1.0f,0);
    hr=CALL(r,BeginScene);if(FAILED(hr))goto done;
    CALL(r,SetPixelShader,0);
    CALL(r,SetVertexShader,D3DFVF_XYZRHW | D3DFVF_TEX1);
#define RS(t,v) CALL(r,SetRenderState,D3DRS_##t,v)
#define TS(t,v) CALL(r,SetTextureStageState,0,D3DTSS_##t,v)
    RS(ZENABLE,FALSE);RS(ZWRITEENABLE,FALSE);RS(ALPHABLENDENABLE,FALSE);
    RS(ALPHATESTENABLE,FALSE);RS(CULLMODE,D3DCULL_NONE);RS(FOGENABLE,FALSE);
    RS(LIGHTING,FALSE);RS(STENCILENABLE,FALSE);RS(FILLMODE,D3DFILL_SOLID);
    RS(COLORWRITEENABLE,15);RS(CLIPPLANEENABLE,0);RS(WRAP0,0);
    TS(COLOROP,D3DTOP_SELECTARG1);TS(COLORARG1,D3DTA_TEXTURE);
    TS(ALPHAOP,D3DTOP_SELECTARG1);TS(ALPHAARG1,D3DTA_TEXTURE);
    TS(MAGFILTER,D3DTEXF_LINEAR);TS(MINFILTER,D3DTEXF_LINEAR);TS(MIPFILTER,D3DTEXF_NONE);
    TS(TEXCOORDINDEX,0);TS(TEXTURETRANSFORMFLAGS,D3DTTFF_DISABLE);
    TS(ADDRESSU,D3DTADDRESS_CLAMP);TS(ADDRESSV,D3DTADDRESS_CLAMP);
    CALL(r,SetTextureStageState,1,D3DTSS_COLOROP,D3DTOP_DISABLE);
    CALL(r,SetTextureStageState,1,D3DTSS_ALPHAOP,D3DTOP_DISABLE);
    CALL(r,SetTexture,0,(IDirect3DBaseTexture8*)d->hdr);
    float h=(float)min(d->h,d->w*9/16),w=h*16.0f/9.0f;
    float x=(d->w-w)*.5f-.5f,y=(d->h-h)*.5f-.5f,u=3840.0f/d->tw,v=2160.0f/d->th;
    Quad q[4]={{x,y,.5f,1,0,0},{x+w,y,.5f,1,u,0},{x,y+h,.5f,1,0,v},{x+w,y+h,.5f,1,u,v}};
    hr=CALL(r,DrawPrimitiveUP,D3DPT_TRIANGLESTRIP,2,q,sizeof(Quad));
    CALL(r,SetTexture,0,NULL);CALL(r,EndScene);
    if(!d->frame||d->frame==30)trace("Resolve %08lx / viewport %lux%lu / output %.0fx%.0f offset %.0f",hr,vp.Width,vp.Height,w,h,x+.5f);
done:
    CALL(r,SetRenderTarget,d->scene,d->depth);
    CALL(r,ApplyStateBlock,token);CALL(r,DeleteStateBlock,token);CALL(r,SetViewport,&vp);
    return hr;
}
// Compare the same camera and weather without changing the saved profile.
static void compareLighting(Dev *d){
    HWND window=GetForegroundWindow();
    DWORD owner=0;
    if(window)GetWindowThreadProcessId(window,&owner);
    BOOL held=owner==GetCurrentProcessId() && !IsIconic(window) && (GetAsyncKeyState(VK_F8)&0x8000);
    if(held && !d->lightHeld){
        d->lighting=!d->lighting;
        trace("Lighting: F8 comparison %s",d->lighting?"on":"off");
    }
    d->lightHeld=held;
}
static HRESULT WINAPI dev_Present(IDirect3DDevice8 *self,const RECT *src,const RECT *dest,HWND win,const RGNDATA *dirty){
    Dev*d=(Dev*)self;
    garageAvailable();
    driveFrame(d);
    uiViewport(d,FALSE);
    // The front end sometimes clears white. Mask only the unused menu margins.
    if(d->classicMenu && d->main && d->world<=65 && d->ui>0 && d->rw*3>d->rh*4){
        LONG gap=(d->rw-d->rh*4/3)/2;
        D3DRECT rects[2]={{0,0,gap,d->rh},{d->rw-gap,0,d->rw,d->rh}};
        CALL(d->real,Clear,2,rects,D3DCLEAR_TARGET,0xff000000,1.0f,0);
    }
#ifdef RCX_GEORGIA
    gePresent(d);
#endif
#ifdef RCX_LOCAL_SHOTS
    // Capture the complete frame before downsampling the 4K scene.
    localShot(d);
#endif
    if(d->uhd)resolveFrame(d);
    if((debug && d->frame%500==0 && d->frame<100000)||d->frame==30){
        trace("frame %lu / calls %lu, UI %lu 3D %lu",d->frame,d->calls,d->ui,d->world);
    }
    if(d->lighting && d->verge && d->verge->frame==d->frame && d->verge->painted &&
       (d->verge->reports==2 || (debug && d->frame%500==0)))
        trace("Lighting: %lu sky binds, %lu terrain shadows, %lu haze draws",d->skyDraws,d->shadowDraws,d->hazeDraws);
    d->skyDraws=d->shadowDraws=d->hazeDraws=0;
    compareLighting(d);
    d->pause.centerY=0;
    d->frame++;d->calls=d->ui=d->world=0;
    return CALL(d->real,Present,src,dest,win,dirty);
}
