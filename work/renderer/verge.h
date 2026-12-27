// Cosmetic 3D grass. The original course owns all driving and collision data.
typedef struct {float x,y,z; DWORD color;} Seed;
#include "layout.h"
#include "blades.h"
typedef struct {DWORD hash,mask;} Tile;
enum { CELL_COUNT=65536, BLADE_VERTS=60000 };
#include "woodland.h"
#include "lighting.h"
#include "sky.h"
#include "crowd.h"
typedef struct Verge {
    DWORD total,course,frame,choices,bound,reports,attempts,racing;
    BOOL painted,grass,gameLayout;
    Woodland woods;
    Crowd crowd;
    Daylight light;
    UINT number;
    D3DMATRIX camera,projection;
    float cx,cy,cz;
    Tile *map;
    DWORD *next;
    DWORD cells[CELL_COUNT];
    Seed *roots;
    Footprint *feet;
    Seed vertices[BLADE_VERTS];
} Verge;
static const GUID stageID={0xab93af46,0x68d2,0x4c0d,{0xbd,0x37,0x9b,0x68,0x4b,0x4f,0x26,0x50}};

static void releaseVerge(Dev *d){
    Verge *v=d->verge;
    if(!v)return;
    closeDaylight(&v->light);
    closeWoods(&v->woods);
    closeCrowd(&v->crowd);
    free(v->map);free(v->next);free(v->roots);free(v->feet);free(v);d->verge=NULL;
}
// Check the controller accessor and active stage fields used by the loader.
// Unknown layouts can still resolve a course from unambiguous terrain tiles.
static BOOL courseLayout(const BYTE *exe,DWORD size){
    if(rcxClassic()){
        return size>=0x272d58 &&
            !memcmp(exe+0xa73e4,"scottish2",10) && !memcmp(exe+0x9569e,"CreateRally8@4",14) &&
            !memcmp(exe+0x52450,"\xb8\x00\x2d\x67\x00\xc3",6) &&
            !memcmp(exe+0x6462f,"\xe8\x1c\xde\xfe\xff\x8b\x50\x54\x8b\x48\x50",11) &&
            !memcmp(exe+0x64314,"\x8b\x15\x0c\x7a\x60\x00",6);
    }
    return size>=0x28ce78 &&
        !memcmp(exe+0xb7c74,"scottish2",10) && !memcmp(exe+0xa6116,"CreateRally8@4",14) &&
        !memcmp(exe+0x53150,"\xb8\x20\xce\x68\x00\xc3",6) &&
        !memcmp(exe+0x651d4,"\x8b\x50\x54\x8b\x48\x50",6);
}
static void initVerge(Dev *d){
    BOOL grass=GetPrivateProfileIntA("Interface","Grass3D",1,".\\RCX-Graphics.ini")!=0;
    BOOL forest=GetPrivateProfileIntA("Interface","Woodland",1,".\\RCX-Graphics.ini")!=0;
    // Load the course table even if grass and decorative props are off.
    // The independently rendered trees now have physical collision faces.
    FILE *f=fopen("RCX-Grass\\stages.bin","rb");
    if(!f)return;
    DWORD header[2];
    if(fread(header,sizeof(DWORD),2,f)==2 && header[0]==0x31584352 && header[1] && header[1]<16384){
        Verge *v=d->verge=calloc(1,sizeof(Verge));
        if(v){
            BYTE *exe=(BYTE*)GetModuleHandleA(NULL);
            if((uintptr_t)exe==0x400000){
                IMAGE_NT_HEADERS *pe=(IMAGE_NT_HEADERS*)(exe+((IMAGE_DOS_HEADER*)exe)->e_lfanew);
                v->gameLayout=courseLayout(exe,pe->OptionalHeader.SizeOfImage);
            }
            initDaylight(&v->light,d->real,v->gameLayout);
            v->grass=grass;
            v->crowd.enabled=GetPrivateProfileIntA("Interface","Spectators",1,".\\RCX-Graphics.ini")!=0;
            v->crowd.flashes=GetPrivateProfileIntA("Interface","CameraFlashes",1,".\\RCX-Graphics.ini")!=0;
            v->woods.enabled=forest;
            v->frame=0xffffffff;
            v->total=header[1];
            v->map=malloc(sizeof(Tile)*v->total);
            if(!v->map || fread(v->map,sizeof(Tile),v->total,f)!=v->total)releaseVerge(d);
            else trace("Grass: %lu texture signatures",v->total);
        }
    }
    fclose(f);
}
// Read three small strips once per managed DXT texture. Cache the stage
// bitset on the resource itself so the cache expires with the texture.
static DWORD courseTile(Verge *v,IDirect3DBaseTexture8 *base){
    DWORD mask=0,size=sizeof(mask);
    if(!base || CALL(base,GetType)!=D3DRTYPE_TEXTURE)return 0;
    if(SUCCEEDED(CALL(base,GetPrivateData,&stageID,&mask,&size)))return mask;
    IDirect3DTexture8 *t=(IDirect3DTexture8*)base;
    D3DSURFACE_DESC s;
    if(SUCCEEDED(CALL(t,GetLevelDesc,0,&s)) && s.Width>=32 && s.Height>=32 &&
       (s.Format==D3DFMT_DXT1||s.Format==D3DFMT_DXT3)){
        D3DLOCKED_RECT b;
        if(SUCCEEDED(CALL(t,LockRect,0,&b,NULL,D3DLOCK_READONLY))){
            DWORD h=2166136261u ^ s.Width ^ (s.Height<<16) ^ s.Format;
            UINT width=s.Width*(s.Format==D3DFMT_DXT1?2:4);
            if(b.pBits && b.Pitch>=(int)width){
                for(int i=1;i<=3;i++){
                    const BYTE *p=(BYTE*)b.pBits+(s.Height*i/16)*b.Pitch+width/2;
                    for(int j=0;j<32;j++)h=(h^p[j])*16777619u;
                }
                DWORD lo=0,hi=v->total;
                while(lo<hi){
                    DWORD mid=(lo+hi)/2;
                    if(v->map[mid].hash<h)lo=mid+1;else hi=mid;
                }
                if(lo<v->total && v->map[lo].hash==h)mask=v->map[lo].mask;
            }
            CALL(t,UnlockRect,0);
        }
        if(debug && v->attempts++<12)trace("Grass: %lu x %lu format %lx mask %lx",s.Width,s.Height,s.Format,mask);
    }
    CALL(base,SetPrivateData,&stageID,&mask,sizeof(mask),0);
    return mask;
}
static HRESULT WINAPI dev_SetTexture(IDirect3DDevice8 *self,DWORD stage,IDirect3DBaseTexture8 *texture){
    Dev *d=(Dev*)self;
#ifdef RCX_GEORGIA
    if(stage==0)texture=geTexture(d,texture);
#endif
    if(stage==0 && texture && d->lighting){
        IDirect3DBaseTexture8 *original=texture;
        texture=skyTexture(d->real,texture);
        if(texture!=original)d->skyDraws++;
    }
    IDirect3DBaseTexture8 *courseSource=texture;
    if(stage==0 && texture && d->main && !d->flat){
        if(d->verge)texture=windScrubTexture(d->real,texture,d->verge->number);
        texture=dirtTexture(&d->dirt,d->real,texture);
    }
    HRESULT hr=CALL(d->real,SetTexture,stage,texture);
    if(SUCCEEDED(hr) && d->verge && stage==0)
        d->verge->bound=courseTile(d->verge,courseSource);
    return hr;
}
static UINT bucket(int x,int z){
    return ((DWORD)x*73856093u ^ (DWORD)z*19349663u)&(CELL_COUNT-1);
}
static void loadCourse(Verge *v,DWORD mask){
    v->course=mask;v->reports=0;
    free(v->roots);free(v->next);v->roots=NULL;v->next=NULL;
    free(v->feet);v->feet=NULL;
    memset(v->cells,0,sizeof(v->cells));
    int number=1;
    while(mask>1){++number;mask>>=1;}
    v->number=number;
    openWoods(&v->woods,number);
    if(!v->grass)return;
    char name[64];snprintf(name,sizeof(name),"RCX-Grass\\%02d.bin",number);
    FILE *file=fopen(name,"rb");
    if(!file)return;
    DWORD n=0;
    if(fread(&n,4,1,file)==1 && n && n<=600000){
        v->roots=malloc(n*sizeof(Seed));v->next=calloc(n,sizeof(DWORD));
        if(v->roots && v->next && fread(v->roots,sizeof(Seed),n,file)==n){
            for(DWORD i=0;i<n;++i){
                Seed p=v->roots[i];
                if(!(fabsf(p.x)<10000 && fabsf(p.y)<10000 && fabsf(p.z)<10000))continue;
                UINT h=bucket((int)floorf(p.x/8),(int)floorf(p.z/8));
                v->next[i]=v->cells[h];v->cells[h]=i+1;
            }
            snprintf(name,sizeof(name),"RCX-Grass\\%02d.slope",number);
            FILE *slope=fopen(name,"rb");
            if(slope){
                v->feet=malloc(n*sizeof(Footprint));
                if(v->feet && fread(v->feet,sizeof(Footprint),n,slope)!=n){
                    free(v->feet);v->feet=NULL;
                }
                fclose(slope);
            }
            trace("Grass: stage %d, %lu roots, %lu tufts, terrain data %d",number,n,n*10,v->feet!=NULL);
        }
    }
    fclose(file);
}

static BOOL beginGrass(IDirect3DDevice8 *r,DWORD *token,IDirect3DVertexBuffer8 **vb,UINT *stride){
    if(FAILED(CALL(r,CreateStateBlock,D3DSBT_ALL,token)))return FALSE;
    CALL(r,GetStreamSource,0,vb,stride);
    CALL(r,SetVertexShader,D3DFVF_XYZ|D3DFVF_DIFFUSE);
    CALL(r,SetPixelShader,0);
    CALL(r,SetTexture,0,NULL);CALL(r,SetTexture,1,NULL);
    CALL(r,SetTextureStageState,0,D3DTSS_COLOROP,D3DTOP_SELECTARG1);
    CALL(r,SetTextureStageState,0,D3DTSS_COLORARG1,D3DTA_DIFFUSE);
    CALL(r,SetTextureStageState,0,D3DTSS_ALPHAOP,D3DTOP_DISABLE);
    CALL(r,SetTextureStageState,1,D3DTSS_COLOROP,D3DTOP_DISABLE);
    CALL(r,SetRenderState,D3DRS_ZENABLE,TRUE);
    CALL(r,SetRenderState,D3DRS_ZWRITEENABLE,TRUE);
    CALL(r,SetRenderState,D3DRS_ZFUNC,D3DCMP_LESSEQUAL);
    CALL(r,SetRenderState,D3DRS_CULLMODE,D3DCULL_NONE);
    CALL(r,SetRenderState,D3DRS_LIGHTING,FALSE);
    CALL(r,SetRenderState,D3DRS_ALPHATESTENABLE,FALSE);
    CALL(r,SetRenderState,D3DRS_ALPHABLENDENABLE,FALSE);
    CALL(r,SetRenderState,D3DRS_SHADEMODE,D3DSHADE_GOURAUD);
    return TRUE;
}
// Six slots per country, in a different order from the scenery files.
enum { SABADURI=1u<<24, TURTLE_LAKE=1u<<25, GEORGIA_MASK=SABADURI|TURTLE_LAKE };
static DWORD courseMask(UINT country,UINT slot){
    static const UINT base[]={4,20,12,8,0,16};
    if(country>=6 || slot>=6)return 0;
#ifdef RCX_GEORGIA
    if(country==2 && slot>=4)return slot==4?SABADURI:TURTLE_LAKE;
#endif
    return slot<4?1u<<(base[country]+slot):0;
}
static DWORD racingCourse(void){
    int screen=FIELD(RCX_ADDR(0x61e9dc,0x607a0c));
    if(screen!=4 && screen!=0x41)return 0;
    // The level loader uses controller +0x50 (country) and +0x54 (active
    // stage). In Rally, +0x48 can still point at the first stage of a pair
    // and the front-end track ID need not advance at all.
    DWORD mask=courseMask(FIELD(RCX_ADDR(0x68ce70,0x672d50)),FIELD(RCX_ADDR(0x68ce74,0x672d54)));
    if(mask==SABADURI && memcmp((const void*)(uintptr_t)RCX_ADDR(0x4b7c2c,0x4a739c),"sabaduri1",10))return 0;
    if(mask==TURTLE_LAKE && memcmp((const void*)(uintptr_t)RCX_ADDR(0x4b7c20,0x4a7390),"turtlelk2",10))return 0;
    return mask;
}
// Georgian roads use one UV set. A texture shared by both courses cannot
// disambiguate scenery in a replay, so wait for a unique tile in that case.
static BOOL terrainBatch(Verge *v,DWORD fvf,DWORD world){
    // One UV set is also common on vehicles. Only draw over a recognised
    // road/ground tile there, never over the vehicle's world transform.
    DWORD route=v->bound&GEORGIA_MASK;
    if(fvf!=0x242 && !(route && fvf==0x142))return FALSE;
    // Do not paint the outgoing course over an incoming terrain batch.
    // Unknown or shared tiles still work with the active level slot.
    if(v->racing && v->bound && !(v->racing&v->bound))return FALSE;
    BOOL terrain=v->racing && world>=4 && fvf==0x242;
    if(terrain)v->choices=v->racing;
    else if(route)v->choices=v->racing?v->racing&route:route;
    else v->choices&=v->bound;
    return v->choices && !(v->choices&(v->choices-1)) &&
        ((v->choices&GEORGIA_MASK) || terrain || world>=8);
}
// Resolve the camera once, before the first terrain draw, so that even
// the nearest strip receives lighting. Render the geometry only on success.
static BOOL prepareVerge(Dev *d){
    Verge *v=d->verge;
    if(v->frame!=d->frame){
        v->painted=FALSE;v->frame=d->frame;v->choices=(1u<<26)-1;
        v->racing=v->gameLayout?racingCourse():0;
    }
    if(v->painted || (!v->bound && !v->racing))return FALSE;
    IDirect3DDevice8 *r=d->real;
    DWORD fvf=d->currentFVF;
    if(!terrainBatch(v,fvf,d->world))return FALSE;
    D3DMATRIX m,w,p;
    if(FAILED(CALL(r,GetTransform,D3DTS_VIEW,&m)) || FAILED(CALL(r,GetTransform,D3DTS_WORLD,&w)) ||
       FAILED(CALL(r,GetTransform,D3DTS_PROJECTION,&p)) || fabsf(p._34)<.5f)return FALSE;
    if(v->course!=v->choices)loadCourse(v,v->choices);
    if(debug && (v->reports<2 || (d->frame<100000 && d->frame%500==0))){
        DWORD start=0,end=0,fog=0;
        CALL(r,GetRenderState,D3DRS_FOGENABLE,&fog);
        CALL(r,GetRenderState,D3DRS_FOGSTART,&start);
        CALL(r,GetRenderState,D3DRS_FOGEND,&end);
        float s,e;
        memcpy(&s,&start,4);memcpy(&e,&end,4);
        trace("Range: frame %lu far %.2f near %.3f fog %lu from %.2f to %.2f",d->frame,
              -p._43/(p._33-p._34),-p._43/p._33,fog,s,e);
    }
    if(debug && v->reports<3)trace("Grass: view %.1f %.1f %.1f world %.2f %.2f %.2f %.2f proj %.3f %.3f",m._41,m._42,m._43,w._11,w._41,w._42,w._43,p._11,p._22);
    // RCX normally precombines view with world and leaves D3DTS_VIEW
    // at identity. Cull in exactly the same space as the terrain pass.
    D3DMATRIX view=m;
    for(int row=0;row<4;row++)for(int col=0;col<4;col++){
        float s=0;
        for(int k=0;k<4;k++)s+=w.m[row][k]*view.m[k][col];
        m.m[row][col]=s;
    }
    float cx=-(m._41*m._11+m._42*m._12+m._43*m._13);
    float cy=-(m._41*m._21+m._42*m._22+m._43*m._23);
    float cz=-(m._41*m._31+m._42*m._32+m._43*m._33);
    if(!(fabsf(cx)<10000 && fabsf(cy)<10000 && fabsf(cz)<10000))return FALSE;
    v->camera=m;v->projection=p;v->cx=cx;v->cy=cy;v->cz=cz;
    Daylight *l=&v->light;
    l->world=w;l->ready=FALSE;l->strength=0;
    l->spectators=v->woods.count && crowdReady(&v->crowd,r);
    if(d->lighting){
        stageLight(l,v->number);
        l->ready=canopyMap(l,&v->woods,r,v->number,cx,cz);
        if(l->ready)l->uv=canopyUV(&m,cx-l->left,cz-l->top);
    }
    v->woods.sunlight=l->strength;
    v->woods.sunX=l->sunX;v->woods.sunZ=l->sunZ;
    return TRUE;
}

static BOOL sameTerrain(Dev *d){
    const Verge *v=d->verge;
    if(!v->painted || !v->light.strength || (v->bound && !(v->bound&v->course)))return FALSE;
    // TEX1 is also used on cars. Require a recognised stage texture and
    // the same world transform as the terrain instead of relying on FVF.
    if(d->currentFVF!=0x242 && !(d->currentFVF==0x142 && (v->bound&v->course)))return FALSE;
    D3DMATRIX w;
    return SUCCEEDED(CALL(d->real,GetTransform,D3DTS_WORLD,&w)) && !memcmp(&w,&v->light.world,sizeof(w));
}

static void drawVerge(Dev *d){
    Verge *v=d->verge;
    v->painted=TRUE;
    IDirect3DDevice8 *r=d->real;
    D3DMATRIX m=v->camera,p=v->projection;
    DWORD fvf=d->currentFVF;
    float cx=v->cx,cy=v->cy,cz=v->cz;
    BOOL georgia=(v->course&GEORGIA_MASK)!=0;
    if(georgia && v->reports<2)
        trace("%s: fvf %lx mask %lx camera %.1f %.1f %.1f",
              v->course==TURTLE_LAKE?"Turtle Lake":"Sabaduri",fvf,v->bound,cx,cy,cz);
    BOOL report=(georgia && v->reports<2) || (debug && (v->reports<3 || (d->frame<100000 && d->frame%500==0)));
    windFrame(&v->woods.wind,v->number,GetTickCount(),d->pause.paused && *d->pause.paused);
    if(v->woods.count)drawWoods(&v->woods,r,&m,&p,cx,cy,cz,report);
    if(v->light.spectators)
        drawCrowd(&v->crowd,r,&v->light,&m,&p,cx,cy,cz,v->number,
                  d->pause.paused && *d->pause.paused,report);
    if(!v->roots||!v->next){v->reports++;return;}
    int bx=(int)floorf(cx/8),bz=(int)floorf(cz/8),count=0;
    DWORD op=0;
    CALL(r,GetTextureStageState,0,D3DTSS_COLOROP,&op);
    float gain=op==D3DTOP_MODULATE2X?2.f:1.f;
    BOOL dry=windDry(v->number);
    DWORD token=0;
    IDirect3DVertexBuffer8 *vb=NULL;
    UINT stride=0;
    int total=0,batches=0,roots=0,close=0;
    HRESULT hr=S_OK;
    LARGE_INTEGER start={0},end,freq;
    if(report)QueryPerformanceCounter(&start);
    for(int i=bx-8;i<=bx+8;i++)for(int j=bz-8;j<=bz+8;j++){
        for(DWORD id=v->cells[bucket(i,j)];id;id=v->next[id-1]){
            Seed a=v->roots[id-1];
            float x=a.x-cx,y=a.y-cy,z=a.z-cz;
            float dd=x*x+y*y+z*z;
            if(dd>=4096.f || dd<.4f)continue;
            if((int)floorf(a.x/8)!=i || (int)floorf(a.z/8)!=j)continue;
            float depth=x*m._13+y*m._23+z*m._33;
            if(depth<.05f || fabsf((x*m._11+y*m._21+z*m._31)*p._11)>depth+.9f ||
               fabsf((x*m._12+y*m._22+z*m._32)*p._22)>depth+1.f)continue;
            // Flush completed patches without dropping the remaining cells.
            if(!total && !count && !beginGrass(r,&token,&vb,&stride))return;
            if(count+BLADE_MAX>BLADE_VERTS){
                hr=CALL(r,DrawPrimitiveUP,D3DPT_TRIANGLELIST,count/3,v->vertices,sizeof(Seed));
                batches++;total+=count;count=0;
                if(FAILED(hr))goto finish;
            }
            Footprint foot=v->feet?v->feet[id-1]:(Footprint){0,0,50,0};
            count+=windBlades(v->vertices+count,a,id,sqrtf(dd),dry,gain*grassLight(&v->light,a.x,a.z),foot,&v->woods.wind);
            roots++;
            if(dd<=225.f)close++;
        }
    }
    if(count){
        hr=CALL(r,DrawPrimitiveUP,D3DPT_TRIANGLELIST,count/3,v->vertices,sizeof(Seed));
        total+=count;batches++;
    }
finish:
    if(batches){
        CALL(r,ApplyStateBlock,token);CALL(r,DeleteStateBlock,token);
        if(vb){CALL(r,SetStreamSource,0,vb,stride);FREECOM(vb);}
    }
    if(report){
        QueryPerformanceCounter(&end);QueryPerformanceFrequency(&freq);
        trace("Grass: camera %.2f %.2f %.2f roots %d close %d blades, %d triangles in %d draws, %.2f ms result %08lx",
              cx,cy,cz,roots,close*(dry?80:120),total/3,batches,
              (double)(end.QuadPart-start.QuadPart)*1000.0/freq.QuadPart,hr);
    }
    v->reports++;
}
