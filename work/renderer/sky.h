// Retain the game's panoramic artwork and weather. Only give recognised
// daylight tiles a second, managed mip chain. The game's own texture is
// never modified, so disabling the preview restores it at the next bind.
typedef struct {DWORD hash; float horizon,sky,haze,depth;} SkyTile;
#include "sky_tiles.h"

static const SkyTile *skyMatch(IDirect3DTexture8 *t,UINT width,UINT levels){
    UINT mip=0;
    while(width>32){width>>=1;++mip;}
    D3DLOCKED_RECT b;
    if(mip>=levels || FAILED(CALL(t,LockRect,mip,&b,NULL,D3DLOCK_READONLY)))return NULL;
    DWORD hash=2166136261u;
    BOOL ok=b.pBits && b.Pitch>=128;
    if(ok){
        for(int y=0;y<32;y++){
            const BYTE *p=(const BYTE*)b.pBits+y*b.Pitch;
            for(int x=0;x<32;x++,p+=4)
                for(int c=0;c<3;c++)hash=(hash^p[c])*16777619u;
        }
    }
    if(FAILED(CALL(t,UnlockRect,mip)) || !ok)return NULL;
    for(UINT i=0;i<sizeof(skyTiles)/sizeof(*skyTiles);i++)
        if(skyTiles[i].hash==hash)return &skyTiles[i];
    return NULL;
}
static float skyRamp(float t){return t<=0?0:t>=1?1:t*t*(3-2*t);}
static BYTE skyByte(float v){return v<=0?0:v>=255?255:(BYTE)(v+.5f);}

static void skyRow(const SkyTile *tile,float y,UINT n,const BYTE *src,BYTE *dst){
    // Cylindrical coordinates keep adjoining panels in phase. Fade the
    // effect out before the ground-only row, including the alpine DXT seam.
    float h=tile->horizon-y;
    float air=skyRamp(1+h/tile->depth);
    float upper=tile->sky*skyRamp((h+.03f)*2.65f);
    float horizon=tile->haze*air*skyRamp(1-h*3.35f);
    for(UINT x=0;x<n;x++,src+=4,dst+=4){
        float r=src[2],g=src[1],b=src[0];
        float l=.299f*r+.587f*g+.114f*b;
        // Deepen blue between the clouds. Keep bright cloud tops neutral
        // and lift their lit faces relative to the darker undersides.
        float blue=upper*skyRamp((b-r-5)/65)*skyRamp(l/90);
        float contrast=upper*(l-185)*.19f*skyRamp(l/120)*skyRamp((255-l)/36);
        r+=contrast-24*blue;
        g+=contrast-11*blue;
        b+=contrast-3*blue;
        // Blue-grey aerial perspective in the low valleys. The brighter
        // cloud deck gets less haze than the receding ridge silhouettes.
        float mist=horizon*(.24f-.16f*skyRamp((l-92)/122));
        dst[0]=skyByte(b+(216-b)*mist);
        dst[1]=skyByte(g+(193-g)*mist);
        dst[2]=skyByte(r+(175-r)*mist);
        dst[3]=src[3];
    }
}
static BOOL skyMip(IDirect3DTexture8 *source,IDirect3DTexture8 *dest,const SkyTile *tile,UINT level,UINT n){
    D3DLOCKED_RECT a,b;
    if(FAILED(CALL(source,LockRect,level,&a,NULL,D3DLOCK_READONLY)))return FALSE;
    BOOL ok=SUCCEEDED(CALL(dest,LockRect,level,&b,NULL,0));
    if(ok){
        ok=a.pBits && b.pBits && a.Pitch>=(int)n*4 && b.Pitch>=(int)n*4;
        for(UINT y=0;ok && y<n;y++)
            skyRow(tile,n>1?(float)y/(n-1):.5f,n,(const BYTE*)a.pBits+y*a.Pitch,(BYTE*)b.pBits+y*b.Pitch);
        if(FAILED(CALL(dest,UnlockRect,level)))ok=FALSE;
    }
    return SUCCEEDED(CALL(source,UnlockRect,level)) && ok;
}
static IDirect3DBaseTexture8 *skyTexture(IDirect3DDevice8 *r,IDirect3DBaseTexture8 *base){
    static const GUID lookup={0xc418f6c0,0x596c,0x4863,{0x86,0x34,0x2b,0x73,0xde,0x10,0x78,0x19}};
    static const GUID owner={0x331341b3,0x2755,0x419a,{0xb7,0xb7,0x42,0x2e,0x07,0xf2,0xef,0x96}};
    if(!base || CALL(base,GetType)!=D3DRTYPE_TEXTURE)return base;
    IDirect3DBaseTexture8 *cached=NULL;
    DWORD bytes=sizeof(cached);
    if(SUCCEEDED(CALL(base,GetPrivateData,&lookup,&cached,&bytes)))return cached?cached:base;
    IDirect3DTexture8 *t=(IDirect3DTexture8*)base,*alt=NULL;
    D3DSURFACE_DESC s;
    if(SUCCEEDED(CALL(t,GetLevelDesc,0,&s)) && s.Width==s.Height &&
       (s.Width==512 || s.Width==256 || s.Width==128) && s.Pool==D3DPOOL_MANAGED &&
       (s.Format==D3DFMT_X8R8G8B8 || s.Format==D3DFMT_A8R8G8B8)){
        UINT levels=CALL(t,GetLevelCount);
        const SkyTile *tile=skyMatch(t,s.Width,levels);
        if(tile && SUCCEEDED(CALL(r,CreateTexture,s.Width,s.Height,levels,0,s.Format,D3DPOOL_MANAGED,&alt))){
            BOOL ok=TRUE;
            for(UINT i=0;ok && i<levels;i++)ok=skyMip(t,alt,tile,i,s.Width>>i);
            // SetPrivateData retains the alternate until the game frees its
            // original. A separate raw lookup keeps binds free of COM refs.
            if(ok && SUCCEEDED(CALL(base,SetPrivateData,&owner,alt,sizeof(IUnknown*),D3DSPD_IUNKNOWN)))
                cached=(IDirect3DBaseTexture8*)alt;
            CALL(alt,Release);
        }
    }
    if(FAILED(CALL(base,SetPrivateData,&lookup,&cached,sizeof(cached),0))){
        if(cached)CALL(base,FreePrivateData,&owner);
        return base;
    }
    return cached?cached:base;
}
