// CPU geometry regression. Optionally pipe little-endian pairs of stage ID
// and RCX .tex data on stdin with --textures to check the real D3D8 binding.
#include <assert.h>
#include <fcntl.h>
#include <io.h>
#include "renderer/rcx.c"

static void checkGeometry(void){
    DWORD state=9171;
    unsigned shrubs=0,spikes=0,desert=0;
    for(unsigned n=1;n<=26;n++){
        Wind w={0};
        windFrame(&w,n,0xffffffb0u,FALSE);
        windFrame(&w,n,20,FALSE);
        assert(fabsf(w.phase-.1f)<.00001f);
        Wind old=w;
        windFrame(&w,n,12120,TRUE);
        assert(w.phase==old.phase);
        windFrame(&w,n,12220,FALSE);
        assert(fabsf(w.phase-.2f)<.00001f);
        windFrame(&w,n,70772,FALSE);
        assert(fabsf(w.phase-.3f)<.00001f);
        BOOL dry=(n>=5 && n<=8) || n==17 || n==19;
        assert(windDry(n)==dry);
        Seed seed={22,1,-37,0xff51aa4e};
        Seed a[BLADE_MAX],b[BLADE_MAX];
        Footprint foot={0,0,124,0};
        int count=windBlades(a,seed,22,4.f,dry,1,foot,&w);
        assert(count>0 && count<=BLADE_MAX);
        assert(windBlades(b,seed,22,4.f,dry,1,foot,&old)==count);
        assert(memcmp(a,b,count*sizeof(*a)));
        for(int i=0;i<count;i++){
            if(a[i].y>seed.y)assert(!memcmp(a+i,b+i,sizeof(*a)));
            if(dry)assert((a[i].color>>16&255)>=(a[i].color>>8&255));
        }
        windFrame(&w,n,78883,TRUE);
        windBlades(b,seed,22,4.f,dry,1,foot,&w);
        assert(!memcmp(a,b,count*sizeof(*a)));

        for(int i=0;i<1800;i++){
            DWORD kind=i%9;
            Plant p={bladeUnit(&state)*2000,12,bladeUnit(&state)*2000,2,
                     kind<6?10.f:1.f,bladeUnit(&state)*6.28f,0xffbac6ba,kind};
            p.tint=windPlantShade(p,n);
            if(dry)assert((p.tint>>16&255)+(n==7?10:0)>(p.tint>>8&255));
            float cs=cosf(p.angle),sn=sinf(p.angle);
            WoodVertex now[WOOD_MAX_ITEM+1]={0},then[WOOD_MAX_ITEM+1]={0};
            assert(windCrown(now,p,cs,sn,&w,20)==now+24);
            assert(windCrown(then,p,cs,sn,&old,20)==then+24);
            for(int j=0;j<24;j++){
                if(now[j].v>0)assert(!memcmp(now+j,then+j,sizeof(*now)));
                assert(now[j].u==then[j].u && now[j].v==then[j].v);
            }
            assert(windCrown(now,p,cs,sn,&w,211.f*211.f)==now+12);
            assert(crown(then,p,cs,sn)==then+12);
            assert(!memcmp(now,then,12*sizeof(*now)));
            if(kind==7 || kind==8)shrubs++;
            if(!windSpikes(p,n))continue;
            assert(kind==7 || kind==8);
            spikes++;
            if(windDesert(n))desert++;
            assert(windSpikeMesh(now,p,&w,20)==now+144);
            assert(windSpikeMesh(then,p,&old,20)==then+144);
            assert(!now[144].tint && !then[144].tint);
            for(int j=0;j<144;j++){
                if(!(j%12))assert(!memcmp(now+j,then+j,sizeof(*now)));
                assert(fabsf(now[j].x-p.x)<p.width && fabsf(now[j].z-p.z)<p.width);
                if(dry)assert((now[j].tint>>16&255)>=(now[j].tint>>8&255));
            }
        }
        w.still=TRUE;
        Gust still=windAt(&w,9,10,1,1);
        assert(!still.dx && !still.dz);
        windFrame(&w,n+1,90120,FALSE);
        assert(!w.phase && w.course==n+1);
    }
    assert(spikes>200 && spikes<shrubs/3 && desert>100);
    printf("26 stages: roots, wind, pause, clock wrap, tints, distant geometry and %u leaf fans OK.\n",spikes);
}

// Exercise the extra draw pass and fixed-function state restoration with a
// single leaf fan. Its silhouette must move as the clock advances and freeze
// on pause. No game window, installed woods, or controller needed.
static void checkFanDraw(IDirect3DDevice8 *r){
    IDirect3DSurface8 *target=NULL,*depth=NULL;
    assert(SUCCEEDED(CALL(r,CreateRenderTarget,256,256,D3DFMT_X8R8G8B8,D3DMULTISAMPLE_NONE,TRUE,&target)));
    assert(SUCCEEDED(CALL(r,CreateDepthStencilSurface,256,256,D3DFMT_D16,D3DMULTISAMPLE_NONE,&depth)));
    assert(SUCCEEDED(CALL(r,SetRenderTarget,target,depth)));
    D3DMATRIX m={0},p={0};
    m._11=m._22=m._33=m._44=1;
    p._11=1;p._22=-1;p._33=1.01f;p._43=-1.01f;p._34=1;
    assert(SUCCEEDED(CALL(r,SetTransform,D3DTS_PROJECTION,&p)));
    assert(SUCCEEDED(CALL(r,SetTransform,D3DTS_WORLD,&m)));
    Plant plant={0,.5f,2.2f,1.9f,1.f,0,0xffededed,7};
    assert(windSpikes(plant,19));
    Woodland woods={.enabled=TRUE,.attempted=TRUE,.count=1,.items=&plant};
    woods.vertices=malloc(WOOD_BUFFER*sizeof(WoodVertex));
    assert(woods.vertices);
    DWORD op;
    assert(SUCCEEDED(CALL(r,GetTextureStageState,0,D3DTSS_COLOROP,&op)));
    unsigned image[3]={0};
    for(int frame=0;frame<3;frame++){
        windFrame(&woods.wind,19,frame*100,frame==2);
        assert(SUCCEEDED(CALL(r,Clear,0,NULL,D3DCLEAR_TARGET|D3DCLEAR_ZBUFFER,0,1,0)));
        assert(SUCCEEDED(CALL(r,BeginScene)));
        drawWoods(&woods,r,&m,&p,0,0,0,FALSE);
        assert(SUCCEEDED(CALL(r,EndScene)));
        DWORD now;
        assert(SUCCEEDED(CALL(r,GetTextureStageState,0,D3DTSS_COLOROP,&now)) && now==op);
        D3DLOCKED_RECT b;
        assert(SUCCEEDED(CALL(target,LockRect,&b,NULL,D3DLOCK_READONLY)));
        int lit=0;
        for(int y=0;y<256;y++)for(int x=0;x<256;x++){
            unsigned c=0xffffff&*(DWORD*)((BYTE*)b.pBits+y*b.Pitch+4*x);
            if(c)lit++;
            image[frame]=(image[frame]^c)*16777619u;
        }
        assert(SUCCEEDED(CALL(target,UnlockRect)));
        assert(lit>100);
    }
    assert(image[0]!=image[1] && image[1]==image[2]);
    free(woods.vertices);
    FREECOM(depth);FREECOM(target);
    puts("D3D8: dry leaf geometry moves, freezes on pause and restores colour state.");
}

static void checkMaterials(void){
    _setmode(_fileno(stdin),_O_BINARY);
    HWND window=CreateWindowA("STATIC","Wind test",WS_POPUP,0,0,64,64,NULL,NULL,GetModuleHandleA(NULL),NULL);
    IDirect3D8 *api=Direct3DCreate8(D3D_SDK_VERSION);assert(window && api);
    D3DDISPLAYMODE mode;
    assert(SUCCEEDED(CALL(api,GetAdapterDisplayMode,D3DADAPTER_DEFAULT,&mode)));
    D3DPRESENT_PARAMETERS pp={0};
    pp.Windowed=TRUE;pp.SwapEffect=D3DSWAPEFFECT_DISCARD;pp.hDeviceWindow=window;
    pp.BackBufferFormat=mode.Format;pp.BackBufferWidth=pp.BackBufferHeight=64;
    IDirect3DDevice8 *r=NULL;
    assert(SUCCEEDED(CALL(api,CreateDevice,0,D3DDEVTYPE_HAL,window,D3DCREATE_SOFTWARE_VERTEXPROCESSING,&pp,&r)));
    checkFanDraw(r);
    unsigned changed=0,seen=0;
    DWORD stage,header[6];
    while(fread(&stage,4,1,stdin)==1){
        assert(fread(header,4,6,stdin)==6 && header[4]==D3DFMT_DXT3);
        UINT n=header[2],levels=header[5];
        assert(n==header[3] && n<=512 && levels<=10);
        IDirect3DTexture8 *src=NULL;
        assert(SUCCEEDED(CALL(r,CreateTexture,n,n,levels,0,D3DFMT_DXT3,D3DPOOL_MANAGED,&src)));
        for(UINT level=0;level<levels;level++){
            D3DLOCKED_RECT b;
            assert(SUCCEEDED(CALL(src,LockRect,level,&b,NULL,0)));
            UINT blocks=((n>>level)+3)/4;
            for(UINT row=0;row<blocks;row++)
                assert(fread((BYTE*)b.pBits+row*b.Pitch,16,blocks,stdin)==blocks);
            assert(SUCCEEDED(CALL(src,UnlockRect,level)));
        }
        IDirect3DBaseTexture8 *base=(IDirect3DBaseTexture8*)src;
        assert(windScrubTexture(r,base,18)==base);
        assert(windScrubTexture(r,base,stage==7?19:7)==base);
        IDirect3DBaseTexture8 *alt=windScrubTexture(r,base,stage);
        assert(windScrubTexture(r,base,stage)==alt);
        if(alt!=base){
            unsigned modified=0;
            IDirect3DTexture8 *dst=(IDirect3DTexture8*)alt;
            assert(CALL(dst,GetLevelCount)==levels);
            for(UINT level=0;level<levels;level++){
                D3DLOCKED_RECT a,b;
                assert(SUCCEEDED(CALL(src,LockRect,level,&a,NULL,D3DLOCK_READONLY)));
                assert(SUCCEEDED(CALL(dst,LockRect,level,&b,NULL,D3DLOCK_READONLY)));
                UINT blocks=((n>>level)+3)/4;
                for(UINT y=0;y<blocks;y++)for(UINT x=0;x<blocks;x++){
                    BYTE *p=(BYTE*)a.pBits+y*a.Pitch+x*16,*q=(BYTE*)b.pBits+y*b.Pitch+x*16;
                    assert(!memcmp(p,q,8) && !memcmp(p+12,q+12,4));
                    modified+=memcmp(p+8,q+8,4)!=0;
                }
                assert(SUCCEEDED(CALL(src,UnlockRect,level)));
                assert(SUCCEEDED(CALL(dst,UnlockRect,level)));
            }
            assert(modified);
            changed++;
        }
        assert(windScrubTexture(r,base,18)==base);
        FREECOM(src);
        seen++;
    }
    assert(changed && changed<seen);
    printf("D3D8: recoloured %u of %u textures, preserved all mip alpha and texel indices.\n",changed,seen);
    FREECOM(r);FREECOM(api);DestroyWindow(window);
}

int main(int argc,char **argv){
    checkGeometry();
    if(argc>1 && !strcmp(argv[1],"--textures"))checkMaterials();
    return 0;
}
