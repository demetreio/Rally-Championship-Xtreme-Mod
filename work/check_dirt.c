// Run through work/dirt_signatures.py STOCK MOD --check --test check_dirt.exe.
#define COBJMACROS
#define INITGUID
#include <windows.h>
#include <d3d8.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <io.h>
#define CALL(r,f,...) ((r)->lpVtbl->f((r),##__VA_ARGS__))
#define CHECK(cond) do{if(!(cond)){fprintf(stderr,"%s failed at %d\n",#cond,__LINE__);exit(1);}}while(0)
#include "renderer/dirt.h"

static void checkMotion(void){
    CarDirt d={.enabled=TRUE};
    dirtFrame(&d,3,FALSE,40,0,100);
    CHECK(!d.step);
    for(DWORD i=2;i<=101;i++)dirtFrame(&d,3,FALSE,40,0,100*i);
    CHECK(d.step>0 && d.step<24);
    float travelled=d.metres;
    dirtFrame(&d,3,TRUE,40,0,10200);
    dirtFrame(&d,3,FALSE,0,1,10300);
    CHECK(d.metres==travelled);
    dirtFrame(&d,3,FALSE,40,1,10400);
    CHECK(d.metres>travelled+8);
    dirtFrame(&d,4,FALSE,40,1,10500);
    CHECK(!d.step && !d.metres);
    dirtFrame(&d,0,FALSE,40,1,10600);
    CHECK(!d.course && !d.step);
    BYTE out[8]={0};
    CHECK(!dirtUnpack((BYTE[]){128},1,out,sizeof(out)));
    CHECK(!dirtUnpack((BYTE[]){0,0,252},3,out,sizeof(out)));
    CHECK(!dirtUnpack((BYTE[]){225,0,0,0},4,out,sizeof(out)));
}

static void checkTexture(IDirect3DDevice8 *real,const DWORD *file,DWORD bytes,BOOL active,BOOL thorough){
    IDirect3DTexture8 *src=NULL;
    D3DFORMAT fmt=(D3DFORMAT)file[4];
    UINT width=file[2],levels=file[5];
    CHECK(width==file[3] && (width==512 || width==1024) && fmt==D3DFMT_A8R8G8B8);
    CHECK(SUCCEEDED(CALL(real,CreateTexture,width,width,levels,0,fmt,D3DPOOL_MANAGED,&src)));
    const BYTE *data=(const BYTE*)file;
    DWORD offset=24;
    for(UINT i=0,n=width;i<levels;i++,n>>=1){
        D3DLOCKED_RECT lock;
        CHECK(offset+4*n*n<=bytes);
        CHECK(SUCCEEDED(CALL(src,LockRect,i,&lock,NULL,0)) && lock.Pitch>=(int)4*n);
        for(UINT y=0;y<n;y++,offset+=4*n)
            memcpy((BYTE*)lock.pBits+lock.Pitch*y,data+offset,4*n);
        CHECK(SUCCEEDED(CALL(src,UnlockRect,i)));
    }
    CHECK(offset==bytes);
    CarDirt d={.enabled=TRUE,.course=14};
    IDirect3DBaseTexture8 *base=(IDirect3DBaseTexture8*)src;
    CHECK(dirtTexture(&d,real,base)==base);
    d.step=24;
    IDirect3DBaseTexture8 *other=dirtTexture(&d,real,base);
    CHECK(other && (other!=base)==active);
    for(int i=0;i<8;i++)CHECK(dirtTexture(&d,real,base)==other);
    if(active){
        IDirect3DTexture8 *alt=(IDirect3DTexture8*)other;
        CHECK(CALL(alt,GetLevelCount)==levels);
        offset=24;
        UINT changed=0,unchanged=0;
        double sums[4]={0};
        for(int pass=0;pass<(thorough?4:1);pass++){
            if(pass==1)d.course=1;
            if(pass==2)d.course=19;
            if(pass==3)d.step=2;
            CHECK(dirtTexture(&d,real,base)==other);
            for(UINT i=0,n=width;i<(pass?1:levels);i++,n>>=1){
                D3DLOCKED_RECT a,b;
                CHECK(SUCCEEDED(CALL(src,LockRect,i,&a,NULL,D3DLOCK_READONLY)));
                CHECK(SUCCEEDED(CALL(alt,LockRect,i,&b,NULL,D3DLOCK_READONLY)));
                for(UINT y=0;y<n;y++,offset+=n*4){
                    const BYTE *p=(BYTE*)a.pBits+y*a.Pitch,*q=(BYTE*)b.pBits+y*b.Pitch;
                    if(!pass)CHECK(!memcmp(p,data+offset,4*n));
                    for(UINT x=0;x<n;x++,p+=4,q+=4){
                        CHECK(p[3]==q[3]);
                        int diff=abs(q[0]-p[0])+abs(q[1]-p[1])+abs(q[2]-p[2]);
                        if(p[3]<248)CHECK(!diff);
                        if(i==0 && !pass){
                            changed+=diff!=0;
                            unchanged+=diff==0;
                        }
                        if(i==0)sums[pass]+=diff;
                    }
                }
                CHECK(SUCCEEDED(CALL(src,UnlockRect,i)));
                CHECK(SUCCEEDED(CALL(alt,UnlockRect,i)));
            }
        }
        CHECK(changed>width*width/100 && unchanged>0);
        if(thorough)CHECK(sums[0]!=sums[1] && sums[1]!=sums[2] && sums[2]>sums[3]);
        dirtFrame(&d,0,FALSE,0,0,0);
        CHECK(dirtTexture(&d,real,base)==base);
        CALL(alt,AddRef);
    }
    CHECK(CALL(src,Release)==0);
    if(active)CHECK(CALL(other,Release)==0);
}

int main(void){
    checkMotion();
    _setmode(_fileno(stdin),_O_BINARY);
    HWND window=CreateWindowA("STATIC","Car dirt test",WS_POPUP,0,0,64,64,NULL,NULL,GetModuleHandleA(NULL),NULL);
    CHECK(window);
    IDirect3D8 *api=Direct3DCreate8(D3D_SDK_VERSION);CHECK(api);
    D3DDISPLAYMODE mode;
    CHECK(SUCCEEDED(CALL(api,GetAdapterDisplayMode,D3DADAPTER_DEFAULT,&mode)));
    D3DPRESENT_PARAMETERS pp={0};
    pp.Windowed=TRUE;pp.SwapEffect=D3DSWAPEFFECT_DISCARD;pp.hDeviceWindow=window;
    pp.BackBufferFormat=mode.Format;pp.BackBufferWidth=pp.BackBufferHeight=64;
    IDirect3DDevice8 *real=NULL;
    CHECK(SUCCEEDED(CALL(api,CreateDevice,0,D3DDEVTYPE_HAL,window,D3DCREATE_SOFTWARE_VERTEXPROCESSING,&pp,&real)));
    DWORD size,count=0;
    while(fread(&size,sizeof(DWORD),1,stdin)==1){
        CHECK(size>=24 && size<=6000000);
        DWORD *data=malloc(size);
        CHECK(data && fread(data,1,size,stdin)==size);
        checkTexture(real,data,size,TRUE,count==0);
        if(!count){
            memset(data+6,127,size-24);
            checkTexture(real,data,size,FALSE,FALSE);
        }
        free(data);
        count++;
    }
    // Each optional car has a race and an arcade exterior.
    CHECK(!ferror(stdin) && (count==56 || count==58 || count==60));
    printf("Verified %lu car exteriors, alpha, clean originals, environments, dirt buildup and reset.\n",count);
    CALL(real,Release);CALL(api,Release);DestroyWindow(window);
    return 0;
}
