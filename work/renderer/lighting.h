// Stage lighting for the fixed-function D3D8 renderer. The shadow map
// multiplies existing surface lighting after the game's terrain blend.
#ifndef RCX_LIGHTING_H
#define RCX_LIGHTING_H
#include "canopy.h"

typedef struct {
    IDirect3DTexture8 *map;
    DWORD *pixels;
    DWORD course;
    UINT slots;
    BOOL ready,failed,readSun,spectators;
    float left,top,sunX,sunZ,strength;
    D3DMATRIX uv,world;
    DWORD haze;
    float density;
} Daylight;

static void closeDaylight(Daylight *l){
    FREECOM(l->map);
    free(l->pixels);
    memset(l,0,sizeof(*l));
}

static void initDaylight(Daylight *l,IDirect3DDevice8 *r,BOOL known){
    D3DCAPS8 caps={0};
    if(SUCCEEDED(CALL(r,GetDeviceCaps,&caps)) && caps.MaxTextureWidth>=CANOPY_SIZE &&
       caps.MaxTextureHeight>=CANOPY_SIZE && (caps.VertexProcessingCaps&D3DVTXPCAPS_TEXGEN))
        l->slots=min(4,min(caps.MaxTextureBlendStages,caps.MaxSimultaneousTextures));
    // Only the updated game has this verified four-word SUN record.
    const BYTE *exe=(const BYTE*)GetModuleHandleA(NULL);
    l->readSun=known && (uintptr_t)exe==0x400000 &&
        !memcmp(exe+0x6b3d0,"\xa1\xd8\xa2\x4b\x00\x89\x01\xa1\xdc\xa2\x4b\x00",12);
}

static void stageLight(Daylight *l,int course){
    // Match the native weather. Stage numbers follow RCX-Grass, one based.
    l->haze=0xb3c2d0;l->density=.00118f;l->strength=1.f;
    if(course<=4){l->haze=0xc0cfe6;l->density=.00135f;}
    else if(course<=8){l->haze=0xe0c6a5;l->density=.00106f;}
    else if(course<=12){l->haze=0xa7b8c5;l->strength=.64f;}
    else if(course==13){l->haze=0xe8a575;l->strength=.86f;}
    else if(course==16){l->haze=0x868aa3;l->strength=.60f;}
    else if(course>=17 && course<=20){l->haze=0xeac6ac;l->density=.00092f;}
    else if(course==24)l->strength=.46f;
    if(course==4 || course==8 || course==20)l->strength=0;
    l->sunX=.71f;l->sunZ=.69f;
    if(l->readSun){
        struct {float x,y,z; DWORD color;} sun;
        memcpy(&sun,(void*)0x4ba2d8,sizeof(sun));
        float n=sun.x*sun.x+sun.y*sun.y+sun.z*sun.z;
        if(n>.94f && n<1.06f && sun.y>.2f){
            l->sunX=sun.x/sun.y;l->sunZ=sun.z/sun.y;
            if((sun.color&0x808080)==0)l->strength=0;
        }
    }
}

// Average adjacent texels at the next mip. The alpha channel is opaque.
static DWORD canopyMean(DWORD a,DWORD b,DWORD c,DWORD d){
    DWORD half=(a&0xfcfcfc)+(b&0xfcfcfc)+(c&0xfcfcfc)+(d&0xfcfcfc);
    DWORD low=(a&0x030303)+(b&0x030303)+(c&0x030303)+(d&0x030303);
    return 0xff000000|((half>>2)+(((low+0x020202)>>2)&0x030303));
}

static BOOL uploadLight(Daylight *l){
    // Keep the full resolution field for grass sampling. Use a smaller
    // scratch tail for all the mip levels, with no per-frame allocation.
    DWORD *mip=l->pixels+CANOPY_SIZE*CANOPY_SIZE;
    DWORD *src=l->pixels;
    for(int n=CANOPY_SIZE,level=0;n;n/=2,level++){
        D3DLOCKED_RECT b;
        if(FAILED(CALL(l->map,LockRect,level,&b,NULL,0)))return FALSE;
        BOOL ok=b.pBits && b.Pitch>=n*4;
        if(ok)for(int y=0;y<n;y++)memcpy((BYTE*)b.pBits+y*b.Pitch,src+y*n,n*4);
        if(FAILED(CALL(l->map,UnlockRect,level)) || !ok)return FALSE;
        for(int y=0;y<n/2;y++)for(int x=0;x<n/2;x++){
            const DWORD *p=src+y*2*n+2*x;
            mip[y*(n/2)+x]=canopyMean(p[0],p[1],p[n],p[n+1]);
        }
        src=mip;
    }
    return TRUE;
}

static BOOL canopyMap(Daylight *l,Woodland *s,IDirect3DDevice8 *r,int course,float x,float z){
    if(l->failed || l->slots<2 || !s->count || !l->strength)return FALSE;
    if(l->map && l->course==course &&
       fabsf(x-l->left-CANOPY_SPAN*.5f)<32 && fabsf(z-l->top-CANOPY_SPAN*.5f)<32)return TRUE;
    if(!l->map){
        l->pixels=malloc(CANOPY_SIZE*CANOPY_SIZE*5);
        if(!l->pixels || FAILED(CALL(r,CreateTexture,CANOPY_SIZE,CANOPY_SIZE,0,0,
                D3DFMT_A8R8G8B8,D3DPOOL_MANAGED,&l->map)))goto failed;
    }
    l->left=floorf(x/32+.5f)*32-CANOPY_SPAN*.5f;
    l->top=floorf(z/32+.5f)*32-CANOPY_SPAN*.5f;
    bakeCanopy(l->pixels,s->casters?s->casters:s->items,s->casters?s->casterCount:s->count,
               course,l->left,l->top,l->sunX,l->sunZ,l->spectators);
    if(l->strength<1.f){
        unsigned amount=(unsigned)(256*l->strength);
        for(int i=0;i<CANOPY_SIZE*CANOPY_SIZE;i++){
            DWORD a=~l->pixels[i];
            l->pixels[i]=~((((a&0xff00ff)*amount>>8)&0xff00ff)|(((a&0xff00)*amount>>8)&0xff00));
        }
    }
    if(!uploadLight(l))goto failed;
    if(l->course!=course)trace("Lighting: stage %d, sun %.2f %.2f, %u texture stages",course,l->sunX,l->sunZ,l->slots);
    l->course=course;
    return TRUE;
failed:
    l->failed=TRUE;
    trace("Lighting: shadow texture unavailable, keeping original terrain");
    return FALSE;
}

// D3D8 supplies view-space positions, so undo camera rotation and
// translation before sampling world X and Z. Y is down in RCX.
static D3DMATRIX canopyUV(const D3DMATRIX *m,float dx,float dz){
    float k=1.f/CANOPY_SPAN;
    D3DMATRIX uv={0};
    uv._11=m->_11*k;uv._21=m->_12*k;uv._31=m->_13*k;
    uv._12=m->_31*k;uv._22=m->_32*k;uv._32=m->_33*k;
    uv._41=dx*k;uv._42=dz*k;uv._33=uv._44=1;
    return uv;
}

static float grassLight(const Daylight *l,float x,float z){
    if(!l->ready)return 1.f;
    float u=(x-l->left)*CANOPY_SCALE,v=(z-l->top)*CANOPY_SCALE;
    if(!(u>=0 && u<CANOPY_SIZE && v>=0 && v<CANOPY_SIZE))return 1.f;
    DWORD color=l->pixels[(int)v*CANOPY_SIZE+(int)u];
    return .15f+.85f*((color>>8)&255)/255.f;
}

static DWORD hazeBlend(DWORD base,DWORD tint){
    // Preserve the weather's own hue and contrast, especially at sunset.
    DWORD result=0;
    for(int shift=0;shift<24;shift+=8){
        DWORD a=(base>>shift)&255,b=(tint>>shift)&255;
        result|=((a*5+b*3+4)/8)<<shift;
    }
    return result;
}

typedef struct {
    DWORD fog[5],stage[12];
    IDirect3DBaseTexture8 *texture;
    D3DMATRIX matrix;
    UINT slot;
    BOOL air;
} LightState;

static const D3DRENDERSTATETYPE fogStates[]={
    D3DRS_FOGENABLE,D3DRS_FOGCOLOR,D3DRS_FOGDENSITY,D3DRS_FOGVERTEXMODE,D3DRS_FOGTABLEMODE
};
static const D3DTEXTURESTAGESTATETYPE lightStates[]={
    D3DTSS_COLOROP,D3DTSS_COLORARG1,D3DTSS_COLORARG2,D3DTSS_ALPHAOP,D3DTSS_ALPHAARG1,
    D3DTSS_TEXCOORDINDEX,D3DTSS_TEXTURETRANSFORMFLAGS,D3DTSS_ADDRESSU,D3DTSS_ADDRESSV,
    D3DTSS_MINFILTER,D3DTSS_MAGFILTER,D3DTSS_MIPFILTER
};

static void beginHaze(IDirect3DDevice8 *r,const Daylight *l,LightState *old){
    for(int i=0;i<5;i++)if(FAILED(CALL(r,GetRenderState,fogStates[i],old->fog+i)))return;
    BOOL enabled=old->fog[0]!=0;
    float density=l->density;
    DWORD tint=l->haze;
    if(enabled){
        // Keep heavy mist, linear weather and special passes intact.
        DWORD mode=old->fog[4]?old->fog[4]:old->fog[3];
        memcpy(&density,&old->fog[2],4);
        if(mode!=D3DFOG_EXP || !(density>0 && density<.0065f))return;
        density=max(.00065f,density*.84f);
        tint=hazeBlend(old->fog[1],tint);
    }else{
        CALL(r,SetRenderState,D3DRS_FOGTABLEMODE,D3DFOG_NONE);
        CALL(r,SetRenderState,D3DRS_FOGVERTEXMODE,D3DFOG_EXP);
        CALL(r,SetRenderState,D3DRS_FOGENABLE,TRUE);
    }
    DWORD bits;memcpy(&bits,&density,4);
    CALL(r,SetRenderState,D3DRS_FOGCOLOR,tint);
    CALL(r,SetRenderState,D3DRS_FOGDENSITY,bits);
    old->air=TRUE;
}

static void endLight(IDirect3DDevice8 *r,LightState *old){
    if(old->slot){
        UINT n=old->slot;
        CALL(r,SetTexture,n,old->texture);
        FREECOM(old->texture);
        CALL(r,SetTransform,D3DTS_TEXTURE0+n,&old->matrix);
        for(int i=0;i<12;i++)CALL(r,SetTextureStageState,n,lightStates[i],old->stage[i]);
    }
    if(old->air)for(int i=0;i<5;i++)CALL(r,SetRenderState,fogStates[i],old->fog[i]);
}

static void beginLight(IDirect3DDevice8 *r,const Daylight *l,LightState *old){
    DWORD shader,blend,z;
    if(!l->strength || FAILED(CALL(r,GetPixelShader,&shader)) || shader ||
       FAILED(CALL(r,GetRenderState,D3DRS_ALPHABLENDENABLE,&blend)) || blend ||
       FAILED(CALL(r,GetRenderState,D3DRS_ZWRITEENABLE,&z)) || !z)return;
    beginHaze(r,l,old);
    if(!l->ready)return;
    // Append to the first free blend stage. Do not overwrite any texture
    // layer the game uses for road markings, surface blends or detail maps.
    UINT n=1;
    for(;n<l->slots;n++){
        DWORD op;
        if(FAILED(CALL(r,GetTextureStageState,n,D3DTSS_COLOROP,&op)))return;
        if(op==D3DTOP_DISABLE)break;
    }
    if(n>=l->slots)return;
    DWORD next;
    if(n+1<8 && (FAILED(CALL(r,GetTextureStageState,n+1,D3DTSS_COLOROP,&next)) || next!=D3DTOP_DISABLE))return;
    for(int i=0;i<12;i++)if(FAILED(CALL(r,GetTextureStageState,n,lightStates[i],old->stage+i)))return;
    if(FAILED(CALL(r,GetTransform,D3DTS_TEXTURE0+n,&old->matrix)) ||
       FAILED(CALL(r,GetTexture,n,&old->texture)))return;
    old->slot=n;
    static const DWORD values[]={D3DTOP_MODULATE,D3DTA_CURRENT,D3DTA_TEXTURE,
        D3DTOP_SELECTARG1,D3DTA_CURRENT,D3DTSS_TCI_CAMERASPACEPOSITION,D3DTTFF_COUNT2,
        D3DTADDRESS_CLAMP,D3DTADDRESS_CLAMP,D3DTEXF_LINEAR,D3DTEXF_LINEAR,D3DTEXF_LINEAR};
    if(FAILED(CALL(r,SetTexture,n,(IDirect3DBaseTexture8*)l->map)) ||
       FAILED(CALL(r,SetTransform,D3DTS_TEXTURE0+n,&l->uv)))goto revert;
    for(int i=0;i<12;i++)if(FAILED(CALL(r,SetTextureStageState,n,lightStates[i],values[i])))goto revert;
    return;
revert:
    endLight(r,old);
    old->slot=0;old->air=FALSE;
}
#endif
