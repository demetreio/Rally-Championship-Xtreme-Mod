// Visible groups share one texture and one dynamic triangle batch. The atlas
// is a managed D3D8 resource. No frame allocations or host input hooks.
#include "fans.h"

typedef struct {
    BOOL enabled,flashes;
    IDirect3DTexture8 *atlas;
    WoodVertex *vertices;
    DWORD lastTick;
    float time,nextFlash,shutter;
    unsigned course,photographer;
} Crowd;

static void closeCrowd(Crowd *c){
    FREECOM(c->atlas);
    free(c->vertices);
    memset(c,0,sizeof(*c));
}

static void crowdClock(Crowd *c,unsigned stage,DWORD tick,BOOL paused){
    if(c->course!=stage){
        c->time=0;c->nextFlash=.7f;c->shutter=-1;c->course=stage;
    }else if(!paused){
        c->time+=.001f*min(100u,tick-c->lastTick);
    }
    c->lastTick=tick;
}

static BOOL crowdReady(Crowd *c,IDirect3DDevice8 *r){
    if(c->enabled && !c->atlas){
        c->vertices=malloc(FAN_BUFFER*sizeof(WoodVertex));
        if(!c->vertices || !fanAtlas(r,&c->atlas)){
            closeCrowd(c);
            trace("Spectators: could not create materials");
        }
    }
    return c->enabled;
}

// At most one short, depth-tested glow in the scene. The camera has to
// be in front of the photographer. Never flash the HUD or the whole frame.
static float shutter(Crowd *c,unsigned id,float facing,float distance2,BOOL paused){
    if(!c->flashes || paused || facing<=0 || distance2<25 || distance2>55*55 ||
       facing*facing<distance2*.12f)return 0;
    if(c->time>=c->nextFlash){
        c->photographer=id;c->shutter=c->time;
        c->nextFlash=c->time+2.35f+.17f*(id%7);
    }
    if(id!=c->photographer)return 0;
    return bladeSat(1.f-(c->time-c->shutter)/.145f);
}

static HRESULT photoGlint(IDirect3DDevice8 *r,const D3DMATRIX *m,FanPoint at,float power){
    WoodVertex q[4];
    for(int i=0;i<4;i++){
        float x=(i&1?.39f:-.39f),y=(i&2?-.39f:.39f);
        FanPoint p=fanPoint(at.x+x*m->_11+y*m->_12,at.y+x*m->_21+y*m->_22,at.z+x*m->_31+y*m->_32);
        q[i]=fanUV(p,bladeColor(0xffffff,power,0),GLINT,i&1,i>>1);
    }
    CALL(r,SetRenderState,D3DRS_ZWRITEENABLE,FALSE);
    CALL(r,SetRenderState,D3DRS_FOGENABLE,FALSE);
    CALL(r,SetRenderState,D3DRS_ALPHABLENDENABLE,TRUE);
    CALL(r,SetRenderState,D3DRS_SRCBLEND,D3DBLEND_ONE);
    CALL(r,SetRenderState,D3DRS_DESTBLEND,D3DBLEND_ONE);
    CALL(r,SetRenderState,D3DRS_BLENDOP,D3DBLENDOP_ADD);
    return CALL(r,DrawPrimitiveUP,D3DPT_TRIANGLESTRIP,2,q,sizeof(WoodVertex));
}

static void drawCrowd(Crowd *c,IDirect3DDevice8 *r,const Daylight *light,const D3DMATRIX *m,
                      const D3DMATRIX *p,float cx,float cy,float cz,unsigned stage,BOOL paused,BOOL report){
    if(!c->atlas || stage<1 || stage>26)return;
    crowdClock(c,stage,GetTickCount(),paused);
    DWORD token=0;
    IDirect3DVertexBuffer8 *vb=NULL;
    UINT stride=0,visible=0;
    HRESULT hr=S_OK;
    WoodVertex *v=c->vertices;
    float power=0;
    FanPoint flash={0};
    unsigned start=fanOffsets[stage-1],end=fanOffsets[stage];
    for(unsigned i=start;i<end;i++){
        const FanSpot *spot=&fanSpots[i];
        float x=spot->x-cx,y=spot->y-cy-1.f,z=spot->z-cz;
        float dd=x*x+y*y+z*z;
        float depth=x*m->_13+y*m->_23+z*m->_33;
        if(dd>FAN_RANGE*FAN_RANGE || depth<-.9f ||
           fabsf((x*m->_11+y*m->_21+z*m->_31)*p->_11)>depth+2.f ||
           fabsf((x*m->_12+y*m->_22+z*m->_32)*p->_22)>depth+2.8f)continue;
        if(!visible){
            if(!beginGrass(r,&token,&vb,&stride))return;
            CALL(r,SetVertexShader,D3DFVF_XYZ|D3DFVF_DIFFUSE|D3DFVF_TEX1);
            hr=CALL(r,SetTexture,0,(IDirect3DBaseTexture8*)c->atlas);
            if(FAILED(hr))goto done;
            CALL(r,SetRenderState,D3DRS_WRAP0,0);
#define FAN_STAGE(t,v) CALL(r,SetTextureStageState,0,D3DTSS_##t,v)
            FAN_STAGE(COLOROP,D3DTOP_MODULATE);
            FAN_STAGE(COLORARG1,D3DTA_TEXTURE);
            FAN_STAGE(COLORARG2,D3DTA_DIFFUSE);
            FAN_STAGE(TEXCOORDINDEX,0);
            FAN_STAGE(TEXTURETRANSFORMFLAGS,D3DTTFF_DISABLE);
            FAN_STAGE(ADDRESSU,D3DTADDRESS_CLAMP);
            FAN_STAGE(ADDRESSV,D3DTADDRESS_CLAMP);
            FAN_STAGE(MAGFILTER,D3DTEXF_LINEAR);
            FAN_STAGE(MINFILTER,D3DTEXF_LINEAR);
            FAN_STAGE(MIPFILTER,D3DTEXF_LINEAR);
            FAN_STAGE(MAXMIPLEVEL,0);
            FAN_STAGE(MIPMAPLODBIAS,0);
#undef FAN_STAGE
        }
        if(v-c->vertices>FAN_BUFFER-FAN_MAX){
            hr=CALL(r,DrawPrimitiveUP,D3DPT_TRIANGLELIST,(v-c->vertices)/3,c->vertices,sizeof(*v));
            if(FAILED(hr))goto done;
            v=c->vertices;
        }
        FanPoint at={0};
        float gain=.26f+.74f*grassLight(light,spot->x,spot->z);
        if(stage==4 || stage==8 || stage==20)gain*=.63f;
        v=fanFigure(v,spot,i,stage,c->time,gain,dd<48*48,&at);
        visible++;
        if(photographer(i)){
            float amount=shutter(c,i,-x*sinf(spot->yaw)-z*cosf(spot->yaw),dd,paused);
            if(amount>0){power=amount;flash=at;}
        }
    }
    if(!visible)return;
    hr=CALL(r,DrawPrimitiveUP,D3DPT_TRIANGLELIST,(v-c->vertices)/3,c->vertices,sizeof(*v));
    if(SUCCEEDED(hr) && power>0)hr=photoGlint(r,m,flash,power);
done:
    CALL(r,ApplyStateBlock,token);CALL(r,DeleteStateBlock,token);
    if(vb){CALL(r,SetStreamSource,0,vb,stride);FREECOM(vb);}
    if(report)trace("Spectators: stage %u, %u of %u visible, result %08lx",stage,visible,end-start,hr);
}
