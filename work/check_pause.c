// Build as x86 with the renderer's d3d8, uuid and user32 libraries.
// Replay the game's identity-projection strips through the actual draw hooks.
#include "renderer/rcx.c"
#define CHECK(expr) do{if(!(expr)){fprintf(stderr,"%s failed at %d\n",#expr,__LINE__);exit(1);}}while(0)

static D3DVIEWPORT8 vp;
static DWORD srcBlend,destBlend,blendEnabled,colorOp;
static float captured[32];
static HRESULT WINAPI getVP(IDirect3DDevice8 *r,D3DVIEWPORT8 *v){*v=vp;return S_OK;}
static HRESULT WINAPI setVP(IDirect3DDevice8 *r,const D3DVIEWPORT8 *v){vp=*v;return S_OK;}
static HRESULT WINAPI state(IDirect3DDevice8 *r,D3DRENDERSTATETYPE t,DWORD *v){
    if(t==D3DRS_SRCBLEND)*v=srcBlend;
    else if(t==D3DRS_DESTBLEND)*v=destBlend;
    else if(t==D3DRS_ALPHABLENDENABLE)*v=blendEnabled;
    else return E_FAIL;
    return S_OK;
}
static HRESULT WINAPI textureState(IDirect3DDevice8 *r,DWORD stage,D3DTEXTURESTAGESTATETYPE t,DWORD *v){
    CHECK(stage==0 && t==D3DTSS_COLOROP);
    *v=colorOp;
    return S_OK;
}
static HRESULT WINAPI strip(IDirect3DDevice8 *r,D3DPRIMITIVETYPE t,UINT n,const void *data,UINT stride){
    CHECK(t==D3DPT_TRIANGLESTRIP && n==2 && stride==32);
    memcpy(captured,data,sizeof(captured));
    return S_OK;
}
static HRESULT WINAPI indexed(IDirect3DDevice8 *r,D3DPRIMITIVETYPE t,UINT first,UINT count,UINT start,UINT n){
    return S_OK;
}
static IDirect3DDevice8Vtbl methods={
    .GetViewport=getVP,.SetViewport=setVP,.GetRenderState=state,
    .GetTextureStageState=textureState,.DrawPrimitiveUP=strip,.DrawIndexedPrimitive=indexed
};
static IDirect3DDevice8 device={&methods};
static void quad(Dev *d,float x,float y,float w,float h,float z){
    float data[32]={0},original[32];
    for(int i=0;i<4;i++){
        data[8*i]=2*(x+(i&1)*w)/d->w-1;
        data[8*i+1]=1-2*(y+(i>>1)*h)/d->h;
        data[8*i+2]=z;
        for(int j=3;j<8;j++)data[8*i+j]=i+j;
    }
    memcpy(original,data,sizeof(data));
    CHECK(SUCCEEDED(dev_DrawPrimitiveUP(&d->iface,D3DPT_TRIANGLESTRIP,2,data,32)));
    CHECK(!memcmp(original,data,sizeof(data)));
    for(int j=0;j<4;j++)CHECK(!memcmp(data+j*8+2,captured+j*8+2,24));
}
static float x(int i){return vp.X+(1+captured[8*i])*vp.Width*.5f;}
static float y(int i){return vp.Y+(1-captured[8*i+1])*vp.Height*.5f;}
#define CHECK_NEAR(a,b) CHECK(fabsf((a)-(b))<.01f)

static void checkGlare(Dev *d){
    UINT hud=min(d->rw,d->rh*4/3);
    srcBlend=D3DBLEND_SRCALPHA;destBlend=D3DBLEND_ONE;
    blendEnabled=TRUE;colorOp=D3DTOP_MODULATE;
    // The textured lens sprites use the same blend as the glare wash.
    dev_DrawIndexedPrimitive(&d->iface,D3DPT_TRIANGLELIST,0,4,0,2);
    CHECK(vp.Width==hud);
    colorOp=D3DTOP_DISABLE;
    dev_DrawIndexedPrimitive(&d->iface,D3DPT_TRIANGLELIST,0,4,0,2);
    CHECK(vp.X==0 && vp.Width==d->rw && vp.Height==d->rh);
    // A smaller strip, even in the same state, keeps the normal HUD.
    quad(d,300,230,30,30,.5f);
    CHECK(vp.X==(d->rw-hud)/2 && vp.Width==hud);
    quad(d,-.5f*d->w,-.5f*d->h,2*d->w,2*d->h,.5f);
    CHECK(vp.X==0 && vp.Width==d->rw && vp.Height==d->rh);
    blendEnabled=FALSE;
    dev_DrawIndexedPrimitive(&d->iface,D3DPT_TRIANGLELIST,0,4,0,2);
    CHECK(vp.Width==hud);
    blendEnabled=TRUE;
    d->classicMenu=TRUE;d->world=0;
    dev_DrawIndexedPrimitive(&d->iface,D3DPT_TRIANGLELIST,0,4,0,2);
    CHECK(vp.Width==hud);
    d->classicMenu=FALSE;d->world=100;
    srcBlend=D3DBLEND_ZERO;destBlend=D3DBLEND_INVSRCALPHA;
}
static void check(UINT w,UINT h,UINT rw,UINT rh,BOOL corner){
    Dev d={0};
    int paused=0;
    float fade=0;
    DWORD rows[17]={0};
    d.pause=(PauseMenu){&paused,&fade,rows,0};
    d.w=w;d.h=h;d.rw=rw;d.rh=rh;d.real=&device;
    d.anchor=corner;d.world=100;d.main=TRUE;d.flat=TRUE;
    vp=(D3DVIEWPORT8){0,0,rw,rh,0,1};
    checkGlare(&d);
    float s=min(rw/640.f,rh/480.f);
    quad(&d,273,231,254,24,.001f);
    CHECK(!d.pause.centerY);
    float oldX=x(0),oldY=y(0);
    paused=1;
    destBlend=D3DBLEND_SRCCOLOR;
    dev_DrawIndexedPrimitive(&d.iface,D3DPT_TRIANGLELIST,0,4,0,2);
    CHECK(vp.Width==rw);
    destBlend=D3DBLEND_INVSRCALPHA;
    dev_DrawIndexedPrimitive(&d.iface,D3DPT_TRIANGLELIST,0,4,0,2);
    CHECK(vp.Width==min(rw,rh*4/3));
    quad(&d,273,231,253,24,.001f);
    CHECK(!d.pause.centerY);
    for(int mask=0;mask<8;mask++){
        rows[1]=mask&1;rows[3]=mask&2;
        rows[15]=rows[16]=mask&4; // Restart background and button form one row.
        int extra=!!rows[1]+!!rows[3]+!!rows[15];
        quad(&d,273,231,254,24,.001f);
        float top=y(0);
        CHECK_NEAR((x(0)+x(1))/2,rw*.5f);
        CHECK_NEAR(x(1)-x(0),254*s);
        CHECK_NEAR(y(2)-y(0),24*s);
        quad(&d,273,303+24*extra,254,25,.001f);
        CHECK_NEAR((top+y(2))/2,rh*.5f);
        // Continue, then Restart when present, then the remaining native rows.
        // The text and cursor hotspot must both land on the rendered button.
        for(int row=0;row<3+extra;row++){
            float mid=267+24*row;
            quad(&d,274,mid-11,252,22,.001f);
            float cx=(x(0)+x(1))/2,cy=(y(0)+y(2))/2;
            CHECK_NEAR(cx,rw*.5f);CHECK_NEAR(cy,top+(36+24*row)*s);
            quad(&d,394,mid-6,12,12,.5f);
            CHECK_NEAR((x(0)+x(1))/2,cx);CHECK_NEAR((y(0)+y(2))/2,cy);
            quad(&d,400,mid,16,32,.001f);
            CHECK_NEAR(x(0),cx);CHECK_NEAR(y(0),cy);
        }
        quad(&d,w-1,h-1,16,32,.001f);
        CHECK(x(0)>rw*.5f && x(1)<=rw+.01f && y(2)<=rh+.01f);
        quad(&d,273,231,254,136,.001f);
        CHECK_NEAR((x(0)+x(1))/2,rw*.5f);CHECK_NEAR((y(0)+y(2))/2,rh*.5f);
    }
    paused=0;
    quad(&d,273,231,254,24,.001f);
    CHECK_NEAR(x(0),oldX);CHECK_NEAR(y(0),oldY);
    printf("%u x %u -> %u x %u: panel %.1f x %.1f, center %.1f,%.1f, corner HUD %d, sun glare OK\n",
           w,h,rw,rh,254*s,97*s,rw*.5f,rh*.5f,corner);
}
int main(void){
    for(int i=0;i<=1;i++){
        check(3440,1440,3440,1440,i);
        check(3440,1440,3840,2160,i);
        check(1920,1080,3840,2160,i);
        check(1920,1080,1920,1080,i);
        check(1024,768,1024,768,i);
    }
    return 0;
}
