// Pass the compiled executable to sky_signatures.py --check --test.
// All game data enters via stdin. Never open a game for writing.
#define COBJMACROS
#define INITGUID
#include <windows.h>
#include <d3d8.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <io.h>
#define CALL(r,f,...) ((r)->lpVtbl->f((r),##__VA_ARGS__))
#define CHECK(cond) do{if(!(cond)){fprintf(stderr,"%s failed at %d\n",#cond,__LINE__);exit(1);}}while(0)
#include "renderer/sky.h"

static void checkTile(IDirect3DDevice8 *real,const DWORD *file,DWORD bytes,BOOL active){
    D3DFORMAT fmt=(D3DFORMAT)file[4];
    BOOL dxt=fmt==D3DFMT_DXT1 || fmt==D3DFMT_DXT3;
    CHECK(file[2]==512 && file[3]==512 && file[5]==10);
    IDirect3DTexture8 *src=NULL;
    CHECK(SUCCEEDED(CALL(real,CreateTexture,512,512,10,0,fmt,D3DPOOL_MANAGED,&src)));
    const BYTE *data=(const BYTE*)file;
    DWORD offset=24;
    for(UINT i=0,n=512;i<10;i++,n>>=1){
        D3DLOCKED_RECT lock;
        UINT rows=dxt?(n+3)/4:n, stride=dxt?rows*(fmt==D3DFMT_DXT1?8:16):4*n;
        CHECK(offset+rows*stride<=bytes);
        CHECK(SUCCEEDED(CALL(src,LockRect,i,&lock,NULL,0)) && lock.Pitch>=(int)stride);
        for(UINT y=0;y<rows;y++,offset+=stride)
            memcpy((BYTE*)lock.pBits+lock.Pitch*y,data+offset,stride);
        CHECK(SUCCEEDED(CALL(src,UnlockRect,i)));
    }
    CHECK(offset==bytes);
    IDirect3DBaseTexture8 *base=(IDirect3DBaseTexture8*)src;
    IDirect3DBaseTexture8 *first=skyTexture(real,base);
    CHECK(first && ((first!=base)==active));
    for(int k=0;k<8;k++)CHECK(skyTexture(real,base)==first);
    if(active){
        IDirect3DTexture8 *other=(IDirect3DTexture8*)first;
        CHECK(CALL(other,GetLevelCount)==10);
        UINT changed=0;
        offset=24;
        for(UINT i=0,n=512;i<10;i++,n>>=1){
            D3DLOCKED_RECT original,result;
            CHECK(SUCCEEDED(CALL(src,LockRect,i,&original,NULL,D3DLOCK_READONLY)));
            CHECK(SUCCEEDED(CALL(other,LockRect,i,&result,NULL,D3DLOCK_READONLY)));
            for(UINT y=0;y<n;y++,offset+=n*4){
                const BYTE *p=(BYTE*)original.pBits+y*original.Pitch;
                const BYTE *q=(BYTE*)result.pBits+y*result.Pitch;
                CHECK(!memcmp(p,data+offset,4*n));
                for(UINT x=0;x<n;x++,p+=4,q+=4){
                    CHECK(p[3]==q[3]);
                    for(UINT j=0;j<3;j++){
                        int delta=abs(q[j]-p[j]);
                        CHECK(delta<=55);
                        if(i==0 && delta)changed++;
                    }
                }
            }
            CHECK(SUCCEEDED(CALL(src,UnlockRect,i)));
            CHECK(SUCCEEDED(CALL(other,UnlockRect,i)));
        }
        CHECK(changed>0);
        CALL(first,AddRef); // One test ref survives the texture's owner.
    }
    CHECK(CALL(src,Release)==0);
    if(active)CHECK(CALL(first,Release)==0);
}

int main(void){
    _setmode(_fileno(stdin),_O_BINARY);
    HWND window=CreateWindowA("STATIC","Sky test",WS_POPUP,0,0,64,64,NULL,NULL,GetModuleHandleA(NULL),NULL);
    CHECK(window);
    IDirect3D8 *api=Direct3DCreate8(D3D_SDK_VERSION);CHECK(api);
    D3DDISPLAYMODE mode;
    CHECK(SUCCEEDED(CALL(api,GetAdapterDisplayMode,D3DADAPTER_DEFAULT,&mode)));
    D3DPRESENT_PARAMETERS pp={0};
    pp.Windowed=TRUE;pp.SwapEffect=D3DSWAPEFFECT_DISCARD;pp.hDeviceWindow=window;
    pp.BackBufferFormat=mode.Format;pp.BackBufferWidth=pp.BackBufferHeight=64;
    IDirect3DDevice8 *real=NULL;
    CHECK(SUCCEEDED(CALL(api,CreateDevice,0,D3DDEVTYPE_HAL,window,D3DCREATE_SOFTWARE_VERTEXPROCESSING,&pp,&real)));
    CHECK(!skyTexture(real,NULL));
    DWORD header[2];
    int tiles=0,changed=0;
    while(fread(header,sizeof(header),1,stdin)==1){
        CHECK(header[0]>=24 && header[0]<2000000 && header[1]<=1);
        DWORD *data=malloc(header[0]);
        CHECK(data && fread(data,1,header[0],stdin)==header[0]);
        checkTile(real,data,header[0],header[1]);
        if(!tiles){
            // A same-size material whose skyline signature is absent must
            // bypass the filter, regardless of its format and brightness.
            memset(data+6,127,header[0]-24);
            checkTile(real,data,header[0],FALSE);
        }
        free(data);
        tiles++;changed+=header[1];
    }
    CHECK(!ferror(stdin) && tiles && changed);
    printf("Verified %d sky panels (%d daylight), mipmaps, alpha, cache and release.\n",tiles,changed);
    CALL(real,Release);CALL(api,Release);DestroyWindow(window);
    return 0;
}
