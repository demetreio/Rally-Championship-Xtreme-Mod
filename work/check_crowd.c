// Check joint motion, pause, atlas upload, depth, camera glow and D3D state.
// Run without arguments, or pass --preview to save a Scottish group as a BMP.
#include <assert.h>
#include "renderer/rcx.c"
#define OK(expr) do{HRESULT ok_=(expr);if(FAILED(ok_)){fprintf(stderr,"%s: %08lx at line %d\n",#expr,ok_,__LINE__);exit(1);}}while(0)
enum { W=1440,H=500 };
static void checkPeople(void){
    static WoodVertex verts[4096];
    assert(fanOffsets[0]==0 && fanOffsets[26]==sizeof(fanSpots)/sizeof(FanSpot));
    for(unsigned stage=1;stage<=26;stage++){
        assert(fanOffsets[stage]-fanOffsets[stage-1]>=50);
        for(unsigned id=fanOffsets[stage-1];id<fanOffsets[stage];id++){
            const FanSpot *spot=&fanSpots[id];
            FanPoint bulb;
            for(int detail=0;detail<=1;detail++){
                WoodVertex *end=fanFigure(verts,spot,id,stage,3.8f,1,detail,&bulb);
                assert(end>verts && end-verts<FAN_MAX && (end-verts)%3==0);
                for(WoodVertex *v=verts;v<end;v++){
                    assert(fabsf(v->x-spot->x)<1 && fabsf(v->z-spot->z)<1);
                    assert(v->y-spot->y<.12f && v->y-spot->y> -2.35f);
                    assert(v->u>0 && v->v>0 && v->u<1 && v->v<1);
                }
            }
        }
    }
    Crowd c={.flashes=TRUE};
    crowdClock(&c,5,100,FALSE);
    crowdClock(&c,5,150,FALSE);
    float t=c.time;
    crowdClock(&c,5,400,TRUE);
    assert(c.time==t && t>0);
    c.time=3;
    assert(!shutter(&c,2,10,110,TRUE));
    assert(!shutter(&c,2,-10,110,FALSE));
    assert(shutter(&c,2,10,110,FALSE)==1);
    assert(!shutter(&c,11,10,110,FALSE));
    c.time+=.06f;
    float fade=shutter(&c,2,10,110,FALSE);
    assert(fade>0 && fade<1);
    c.time+=.14f;
    assert(!shutter(&c,2,10,110,FALSE));
    c.flashes=FALSE;c.time=10;
    assert(!shutter(&c,2,10,110,FALSE));
    crowdClock(&c,6,550,FALSE);
    assert(c.time==0 && c.shutter<0);
}

static DWORD first[H][W],second[H][W];
static void readback(IDirect3DSurface8 *s,DWORD dest[H][W]){
    D3DLOCKED_RECT b;
    OK(CALL(s,LockRect,&b,NULL,D3DLOCK_READONLY));
    unsigned filled=0;
    for(int y=0;y<H;y++){
        memcpy(dest[y],(BYTE*)b.pBits+y*b.Pitch,4*W);
        for(int x=0;x<W;x++)if((dest[y][x]&0xffffff)!=0x697367)filled++;
    }
    OK(CALL(s,UnlockRect));
    assert(filled>5000);
}
static void saveFrame(void){
    BITMAPFILEHEADER f={0x4d42,54+sizeof(first),0,0,54};
    BITMAPINFOHEADER h={40,W,-H,1,32,BI_RGB,sizeof(first)};
    FILE *file=fopen("crowd-preview.bmp","wb");assert(file);
    fwrite(&f,1,sizeof(f),file);fwrite(&h,1,sizeof(h),file);
    fwrite(first,1,sizeof(first),file);fclose(file);
}
int main(int argc,char **argv){
    checkPeople();
    HWND w=CreateWindowA("STATIC","Crowd test",WS_POPUP,0,0,64,64,NULL,NULL,GetModuleHandleA(NULL),NULL);
    IDirect3D8 *api=Direct3DCreate8(D3D_SDK_VERSION);assert(w && api);
    D3DDISPLAYMODE mode;
    OK(CALL(api,GetAdapterDisplayMode,D3DADAPTER_DEFAULT,&mode));
    D3DPRESENT_PARAMETERS pp={0};
    pp.Windowed=TRUE;pp.SwapEffect=D3DSWAPEFFECT_DISCARD;pp.hDeviceWindow=w;
    pp.BackBufferFormat=mode.Format;pp.BackBufferWidth=pp.BackBufferHeight=64;
    IDirect3DDevice8 *r=NULL;
    OK(CALL(api,CreateDevice,0,D3DDEVTYPE_HAL,w,D3DCREATE_SOFTWARE_VERTEXPROCESSING,&pp,&r));
    IDirect3DSurface8 *target=NULL,*depth=NULL;
    OK(CALL(r,CreateRenderTarget,W,H,D3DFMT_X8R8G8B8,D3DMULTISAMPLE_NONE,TRUE,&target));
    OK(CALL(r,CreateDepthStencilSurface,W,H,D3DFMT_D16,D3DMULTISAMPLE_NONE,&depth));
    OK(CALL(r,SetRenderTarget,target,depth));
    Crowd c={.enabled=TRUE,.flashes=TRUE};
    assert(crowdReady(&c,r));
    Daylight light={0};
    unsigned id=fanOffsets[12];
    while(!photographer(id))id++;
    const FanSpot *s=&fanSpots[id];
    float cs=cosf(s->yaw),sn=sinf(s->yaw);
    float x=s->x+sn*5.7f,y=s->y-1,z=s->z+cs*5.7f;
    D3DMATRIX m={0},p={0};
    m._11=cs;m._31=-sn;m._22=-1;m._13=-sn;m._33=-cs;m._44=1;
    m._41=-x*cs+z*sn;m._42=y;m._43=x*sn+z*cs;
    p._22=4.2f;p._11=p._22*H/W;p._33=1.0001f;p._43=-.1f;p._34=1;
    OK(CALL(r,SetTransform,D3DTS_PROJECTION,&p));
    OK(CALL(r,SetTransform,D3DTS_WORLD,&m));
    OK(CALL(r,SetRenderState,D3DRS_ZWRITEENABLE,FALSE));
    OK(CALL(r,SetRenderState,D3DRS_ALPHABLENDENABLE,FALSE));
    DWORD value;float firstTime=0;
    for(int i=0;i<4;i++){
        c.course=13;c.time=i==3?4.f:i?firstTime:2.f;c.lastTick=GetTickCount();
        c.flashes=i==0;
        OK(CALL(r,Clear,0,NULL,D3DCLEAR_TARGET|D3DCLEAR_ZBUFFER,0xff697367,1.f,0));
        OK(CALL(r,BeginScene));
        drawCrowd(&c,r,&light,&m,&p,x,y,z,13,i>0,FALSE);
        OK(CALL(r,EndScene));
        OK(CALL(r,GetRenderState,D3DRS_ZWRITEENABLE,&value));assert(!value);
        OK(CALL(r,GetRenderState,D3DRS_ALPHABLENDENABLE,&value));assert(!value);
        if(i==0){
            firstTime=c.time;assert(c.shutter>0);
            readback(target,first);
            if(argc==2 && !strcmp(argv[1],"--preview"))saveFrame();
        }else{
            readback(target,second);
            if(i==1){
                assert(memcmp(first,second,sizeof(first)));
                memcpy(first,second,sizeof(first));
            }else if(i==2)assert(!memcmp(first,second,sizeof(first)));
            else assert(memcmp(first,second,sizeof(first)));
        }
    }
    closeCrowd(&c);
    FREECOM(depth);FREECOM(target);FREECOM(r);FREECOM(api);DestroyWindow(w);
    printf("Passed %u spectator meshes, D3D8 readback, motion, pause and flash checks.\n",fanOffsets[26]);
    return 0;
}
