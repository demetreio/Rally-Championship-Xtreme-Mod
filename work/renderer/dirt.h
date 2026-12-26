// Progressive bodywork splatter. Original textures stay clean for menus and
// the next stage. Only fingerprinted car exteriors receive a managed copy.
#include "dirt_archive.h"
typedef struct {DWORD hash;UINT width;const char *name;} DirtPanel;
#include "dirt_panels.h"

typedef struct {
    BOOL enabled;
    DWORD tick;
    UINT course,step;
    float metres;
} CarDirt;

static void dirtInit(CarDirt *d){
    memset(d,0,sizeof(*d));
    d->enabled=GetPrivateProfileIntA("Interface","CarDirt",1,".\\RCX-Graphics.ini")!=0;
}

static void dirtFrame(CarDirt *d,UINT course,BOOL paused,float speedMps,float slip,DWORD now){
    DWORD elapsed=now-d->tick;
    d->tick=now;
    if(course>26 || !d->enabled)course=0;
    if(d->course!=course){
        d->course=course;d->step=0;d->metres=0;
        return;
    }
    if(!course || paused || elapsed>500 || !(speedMps>.7f && speedMps<130.f))return;
    if(!(slip>=0 && slip<=1))slip=0;
    d->metres+=.001f*elapsed*speedMps*(1.f+1.9f*slip);
    // A quick first coat, then progressively slower build-up. Update only
    // on quantised transitions, never on every draw call.
    d->step=(UINT)min(24.f,28.f*d->metres/(d->metres+710.f));
}

static const char *dirtCar(IDirect3DTexture8 *t,UINT width){
    D3DLOCKED_RECT b;
    if(FAILED(CALL(t,LockRect,0,&b,NULL,D3DLOCK_READONLY)))return NULL;
    DWORD h=2166136261u;
    BOOL ok=b.pBits && b.Pitch>=(int)width*4;
    if(ok){
        const UINT rows[]={3,7,10,13};
        for(int i=0;i<4;i++){
            const BYTE *p=(BYTE*)b.pBits+rows[i]*width/16*b.Pitch+2*width;
            for(int j=0;j<32;j++,p+=4)for(int c=0;c<3;c++)h=(h^p[c])*16777619u;
        }
    }
    if(FAILED(CALL(t,UnlockRect,0)) || !ok)return NULL;
    for(UINT i=0;i<sizeof(dirtPanels)/sizeof(*dirtPanels);i++)
        if(dirtPanels[i].hash==h && dirtPanels[i].width==width)return dirtPanels[i].name;
    return NULL;
}

static UINT dirtGrain(UINT x,UINT y){
    UINT v=x*0x85ebca6bu+y*0xc2b2ae35u+0x9e3779b9u;
    v=(v^(v>>16))*0x7feb352du;
    return v^(v>>15);
}

static DWORD dirtTone(UINT course){
    if(course<=4)return 0xd5dce1; // Packed snow
    if(course<=8)return 0xb47c49; // Red earth
    if(course==17 || course==19)return 0xc39c6a; // Desert sand
    if(course<=12 || course>24)return 0x847668; // Road grime
    return 0x654936; // Wet woodland
}

static BOOL dirtBake(IDirect3DTexture8 *source,IDirect3DTexture8 *dest,UINT width,
                     const BYTE *mask,const CarDirt *d){
    DWORD tint=dirtTone(d->course);
    float strength=d->step/24.f;
    if((d->course>=9 && d->course<=12) || d->course>24)strength*=.62f;
    BYTE coat[256];
    for(int i=0;i<256;i++)
        coat[i]=(BYTE)(strength*(.45f*i+4.4f*sqrtf((float)i)));
    UINT levels=CALL(source,GetLevelCount);
    for(UINT level=0,n=width;level<levels;level++,n>>=1){
        D3DLOCKED_RECT a,b;
        if(!n || FAILED(CALL(source,LockRect,level,&a,NULL,D3DLOCK_READONLY)))return FALSE;
        BOOL ok=SUCCEEDED(CALL(dest,LockRect,level,&b,NULL,0));
        if(ok){
            ok=a.pBits && b.pBits && a.Pitch>=(int)n*4 && b.Pitch>=(int)n*4;
            for(UINT y=0;ok && y<n;y++){
                const BYTE *p=(BYTE*)a.pBits+y*a.Pitch;
                BYTE *q=(BYTE*)b.pBits+y*b.Pitch;
                UINT v=y*DIRT_RES/n;
                memcpy(q,p,n*4);
                for(UINT x=0;x<n;x++,p+=4,q+=4){
                    // Ignore transparent trim, glass and cutouts.
                    if(p[3]<248)continue;
                    UINT u=x*DIRT_RES/n;
                    UINT amount=coat[mask[v*DIRT_RES+u]];
                    if(!amount)continue;
                    // Grain and irregular clumps remain locked to the car's UVs.
                    UINT grain=dirtGrain(u,v),fine=dirtGrain(x,y);
                    int shade=256;
                    if(n>=128){
                        int patch=(int)(grain&63)-31;
                        shade+=patch+(int)(fine&31)-15;
                        amount=(amount*(232+(grain>>26)))>>8;
                        if(((grain>>8)&31)==0)amount=min(220u,amount*2+8);
                    }
                    for(int c=0;c<3;c++){
                        int pigment=(int)((tint>>(c*8))&255)*shade>>8;
                        q[c]=(BYTE)((p[c]*(256-amount)+min(255,pigment)*amount+128)>>8);
                    }
                }
            }
            if(FAILED(CALL(dest,UnlockRect,level)))ok=FALSE;
        }
        if(FAILED(CALL(source,UnlockRect,level)) || !ok)return FALSE;
    }
    return TRUE;
}

typedef struct {
    IDirect3DTexture8 *copy;
    UINT width,course,step;
} DirtBinding;

static IDirect3DBaseTexture8 *dirtTexture(CarDirt *d,IDirect3DDevice8 *r,IDirect3DBaseTexture8 *base){
    static const GUID lookup={0xc418a7d6,0xc0ad,0x4ca3,{0x8c,0x10,0x36,0x99,0x83,0x8f,0x0e,0x12}};
    static const GUID owner={0x331cf510,0xf612,0x40b8,{0xb7,0x8b,0x42,0xba,0x07,0x90,0x1f,0x77}};
    static const GUID coverage={0xabe614f9,0x8726,0x4284,{0x83,0x34,0x1b,0x91,0xf9,0xbb,0x51,0x44}};
    if(!base || !d->course || !d->enabled || CALL(base,GetType)!=D3DRTYPE_TEXTURE)return base;
    IDirect3DTexture8 *t=(IDirect3DTexture8*)base;
    DirtBinding rec={0};
    DWORD bytes=sizeof(rec);
    if(FAILED(CALL(base,GetPrivateData,&lookup,&rec,&bytes))){
        D3DSURFACE_DESC s;
        if(SUCCEEDED(CALL(t,GetLevelDesc,0,&s)) && s.Width==s.Height && s.Pool==D3DPOOL_MANAGED &&
           (s.Width==1024 || s.Width==512 || s.Width==256 || s.Width==128 || s.Width==64) &&
           (s.Format==D3DFMT_A8R8G8B8 || s.Format==D3DFMT_X8R8G8B8)){
            const char *car=dirtCar(t,s.Width);
            BYTE *mask=car?malloc(DIRT_PIXELS):NULL;
            if(mask && dirtCoverage(car,mask) &&
               SUCCEEDED(CALL(base,SetPrivateData,&coverage,mask,DIRT_PIXELS,0))){
                IDirect3DTexture8 *alt=NULL;
                UINT levels=CALL(t,GetLevelCount);
                if(SUCCEEDED(CALL(r,CreateTexture,s.Width,s.Height,levels,0,
                                  s.Format,D3DPOOL_MANAGED,&alt))){
                    if(SUCCEEDED(CALL(base,SetPrivateData,&owner,alt,sizeof(IUnknown*),D3DSPD_IUNKNOWN))){
                        rec.copy=alt;rec.width=s.Width;
                    }
                    CALL(alt,Release);
                }
            }
            free(mask);
        }
        if(FAILED(CALL(base,SetPrivateData,&lookup,&rec,sizeof(rec),0))){
            if(rec.copy)CALL(base,FreePrivateData,&owner);
            return base;
        }
    }
    if(!rec.copy || !d->step)return base;
    if(rec.course!=d->course || rec.step!=d->step){
        BYTE *mask=malloc(DIRT_PIXELS);
        bytes=DIRT_PIXELS;
        BOOL ok=mask && SUCCEEDED(CALL(base,GetPrivateData,&coverage,mask,&bytes)) &&
              bytes==DIRT_PIXELS && dirtBake(t,rec.copy,rec.width,mask,d);
        free(mask);
        if(!ok)return base;
        rec.course=d->course;rec.step=d->step;
        if(FAILED(CALL(base,SetPrivateData,&lookup,&rec,sizeof(rec),0)))return base;
    }
    return (IDirect3DBaseTexture8*)rec.copy;
}
