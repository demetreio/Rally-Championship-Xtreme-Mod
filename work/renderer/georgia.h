// Georgian Rally extension for the one supported 32-bit menu layout.
// The original game allocates 36 track records. ID 16 has no stock course.
// Keep the original country and stage handlers, including their transition
// to the car screen. This module is compiled only for the separate profile.
typedef struct {
    IDirect3DTexture8 *button[3];
    BOOL ready,enabled,down,chosen,entering;
    IDirect3DTexture8 *poster[3];
    DWORD masked,attempted,panels;
    int lastScreen,lastTrack;
} GeorgianMenu;
static GeorgianMenu ge;
#define FIELD(address) (*(volatile int*)(uintptr_t)(address))
#include "georgia_art.h"
static void geRelease(void){
    for(int i=0;i<3;i++){FREECOM(ge.button[i]);FREECOM(ge.poster[i]);}
    memset(&ge,0,sizeof(ge));
}
static BOOL geLoad(IDirect3DDevice8 *r){
    if((uintptr_t)GetModuleHandleA(NULL)!=0x400000 ||
        memcmp((void*)0x4b7c2c,"sabaduri1",10)!=0 ||
        memcmp((void*)0x4b7c74,"scottish2",10)!=0 ||
        GetFileAttributesA("Levels\\sabaduri1.rcx")==INVALID_FILE_ATTRIBUTES)return FALSE;
    for(int i=0;i<3;++i){
        char file[80];
        int width=i==2?1024:512, height=i==2?1024:128;
        if(i==2)strcpy(file,"RCX-Grass\\georgia-card.bgra");
        else snprintf(file,sizeof(file),"RCX-Grass\\georgia%d.bgra",i);
        FILE *f=fopen(file,"rb");
        if(!f)return FALSE;
        HRESULT hr=CALL(r,CreateTexture,width,height,1,0,D3DFMT_A8R8G8B8,D3DPOOL_MANAGED,&ge.button[i]);
        D3DLOCKED_RECT b;
        if(FAILED(hr)||FAILED(CALL(ge.button[i],LockRect,0,&b,NULL,0))){fclose(f);return FALSE;}
        BOOL ok=b.pBits && b.Pitch>=width*4;
        for(int j=0;j<height&&ok;++j)
            ok=fread((BYTE*)b.pBits+j*b.Pitch,1,width*4,f)==(size_t)width*4;
        CALL(ge.button[i],UnlockRect,0);
        fclose(f);
        if(!ok)return FALSE;
    }
    trace("Georgian Rally: optional course 16 / Sabaduri Forest");
    return TRUE;
}
static void geDraw(Dev*d,BOOL highlight,float mx,float my,BOOL intro){
    IDirect3DDevice8*r=d->real;
    DWORD token=0;
    if(FAILED(CALL(r,CreateStateBlock,D3DSBT_ALL,&token)))return;
    if(SUCCEEDED(CALL(r,BeginScene))){
        D3DVIEWPORT8 vp={0,0,d->rw,d->rh,0,1};
        CALL(r,SetViewport,&vp);CALL(r,SetVertexShader,D3DFVF_XYZRHW|D3DFVF_TEX1);
        CALL(r,SetPixelShader,0);
#define GS(t,v) CALL(r,SetRenderState,D3DRS_##t,v)
#define GT(t,v) CALL(r,SetTextureStageState,0,D3DTSS_##t,v)
        GS(ZENABLE,FALSE);GS(ZWRITEENABLE,FALSE);GS(ALPHATESTENABLE,FALSE);GS(ALPHABLENDENABLE,TRUE);
        GS(SRCBLEND,D3DBLEND_SRCALPHA);GS(DESTBLEND,D3DBLEND_INVSRCALPHA);
        GS(CULLMODE,D3DCULL_NONE);GS(FOGENABLE,FALSE);GS(LIGHTING,FALSE);
        GS(STENCILENABLE,FALSE);GS(WRAP0,0);GS(COLORWRITEENABLE,15);
        GT(COLOROP,D3DTOP_SELECTARG1);GT(COLORARG1,D3DTA_TEXTURE);
        GT(ALPHAOP,D3DTOP_SELECTARG1);GT(ALPHAARG1,D3DTA_TEXTURE);
        GT(MAGFILTER,D3DTEXF_LINEAR);GT(MINFILTER,D3DTEXF_LINEAR);GT(MIPFILTER,D3DTEXF_NONE);
        GT(TEXCOORDINDEX,0);GT(TEXTURETRANSFORMFLAGS,D3DTTFF_DISABLE);
        GT(ADDRESSU,D3DTADDRESS_CLAMP);GT(ADDRESSV,D3DTADDRESS_CLAMP);
        CALL(r,SetTextureStageState,1,D3DTSS_COLOROP,D3DTOP_DISABLE);
        CALL(r,SetTextureStageState,1,D3DTSS_ALPHAOP,D3DTOP_DISABLE);
        CALL(r,SetTexture,0,(IDirect3DBaseTexture8*)ge.button[!!highlight]);
        float frame=d->classicMenu?min((float)d->rw,d->rh*4.f/3):d->rw;
        if(intro){
            geStill(d,frame);
            goto end_draw;
        }
        float x=(d->rw-frame)*.5f+frame*110/800-.5f,y=d->rh*100.f/600-.5f;
        float w=frame*144/800,h=d->rh*36.f/600;
        Quad q[4]={{x,y,.5f,1,0,0},{x+w,y,.5f,1,1,0},{x,y+h,.5f,1,0,1},{x+w,y+h,.5f,1,1,1}};
        CALL(r,DrawPrimitiveUP,D3DPT_TRIANGLESTRIP,2,q,sizeof(Quad));
        if(ge.chosen){
            x=(d->rw-frame)*.5f+frame*420/800-.5f;y=d->rh*85.f/600-.5f;
            w=frame*360/800;h=d->rh*440.f/600;
            Quad panel[4]={{x,y,.5f,1,0,0},{x+w,y,.5f,1,1,0},{x,y+h,.5f,1,0,1},{x+w,y+h,.5f,1,1,1}};
            CALL(r,SetTexture,0,(IDirect3DBaseTexture8*)ge.button[2]);
            CALL(r,DrawPrimitiveUP,D3DPT_TRIANGLESTRIP,2,panel,sizeof(Quad));
        }
        // RCX draws the pointer into the back buffer before our menu layer.
        if((mx>=110&&mx<=254&&my>=100&&my<=136) ||
           (ge.chosen&&mx>=420&&mx<=780&&my>=85&&my<=525)){
            CALL(r,SetTexture,0,NULL);
            CALL(r,SetVertexShader,D3DFVF_XYZRHW|D3DFVF_DIFFUSE);
            GT(COLORARG1,D3DTA_DIFFUSE);GT(ALPHAARG1,D3DTA_DIFFUSE);
            float sx=frame/800,sy=d->rh/600.f;
            x=(d->rw-frame)*.5f+mx*sx-.5f;y=my*sy-.5f;
            typedef struct {float x,y,z,w;DWORD c;} Pointer;
            for(int j=0;j<2;j++){
                DWORD c=j?0xffffffff:0xff0a2430;
                Pointer tri[3]={{x+j*sx,y+2*j*sy,.5f,1,c},
                                {x+(3+.5f*j)*sx,y+(16-2*j)*sy,.5f,1,c},
                                {x+(12-2*j)*sx,y+(11-.5f*j)*sy,.5f,1,c}};
                CALL(r,DrawPrimitiveUP,D3DPT_TRIANGLELIST,1,tri,sizeof(Pointer));
            }
        }
end_draw:
        CALL(r,EndScene);
#undef GS
#undef GT
    }
    CALL(r,ApplyStateBlock,token);CALL(r,DeleteStateBlock,token);
}
// These fields belong to this version's in-process race and menu data only.
// Controller offsets +48 and +54 mirror the current local course, +50 the
// country bank. Selecting any existing rally returns to ordinary controls.
static void geSelect(int country,int local){
    FIELD(0x68ce70)=FIELD(0x622a08)=country;
    FIELD(0x68ce68)=FIELD(0x68ce74)=FIELD(0x622a0c)=local;
    FIELD(0x61e9bc)=country*6+local;
}
// The menu uses 800 x 600 design coordinates. A click on empty space
// between countries must not cancel the selection.
static BOOL geCountryHit(float x,float y){
    static const int origin[][2]={{134,166},{144,231},{163,295},{189,359},{225,423},{274,487}};
    for(int i=0;i<6;i++)if(x>=origin[i][0] && x<=origin[i][0]+130 &&
                            y>=origin[i][1] && y<=origin[i][1]+24)return TRUE;
    return FALSE;
}
// In Single Stage the stock form still owns Stage 1. Hide the other
// three hit targets while the one-course card covers them. Use only the
// current form's registered widgets, never pointers from a previous page.
static void geStageControls(BOOL mask){
    if(!mask && !ge.masked)return;
    if(FIELD(0x61e524)!=0x4b0710)return;
    int n=FIELD(0x61e52c);
    if(n<4 || n>127)return;
    for(int i=1;i<4;i++){
        uintptr_t def=0x4b0710+i*20;
        if(FIELD(0x6b9a40+4*(n-4+i))!=(int)def)continue;
        uintptr_t item=(uintptr_t)FIELD(def+16);
        if(!item || FIELD(item+0xbc)!=8 || FIELD(item+0xc8)!=FIELD(def+12) ||
           memcmp((const char*)(item+12),"Stage",5)!=0 || *(char*)(item+17)!='1'+i)continue;
        if(mask && (FIELD(item)&2)){
            if(!ge.masked)trace("Georgian Rally: Stage 1 only");
            ge.masked|=1u<<i;
            FIELD(item)&=~6;
        }else if(!mask && (ge.masked&(1u<<i))){
            FIELD(item)|=2;
            ge.masked&=~(1u<<i);
        }
    }
}
static void gePresent(Dev*d){
    if(!ge.ready){ge.ready=TRUE;ge.enabled=geLoad(d->real);}
    if(!ge.enabled)return;
    int screen=FIELD(0x61e9dc), phase=FIELD(0x61e9c4), bank=FIELD(0x68ce70);
    int slot=FIELD(0x68ce68), track=FIELD(0x61e9bc);
    if(screen!=0x57)ge.masked=0;
    if(screen==0x42)ge.chosen=ge.entering=FALSE;
    BOOL rally=screen==0x58 && FIELD(0x4b2c90)==1;
    BOOL stages=screen==0x57 && FIELD(0x4b2c74)==1;
    if(ge.lastScreen!=screen || (screen!=0x57 && screen!=0x58 && ge.lastTrack!=track)){
        trace("Menu %x phase %d / %d:%d track %d / mode %x fed %d",screen,phase,bank,slot,track,FIELD(0x68ce4c),FIELD(0x61e9d8));
        ge.lastScreen=screen;ge.lastTrack=track;
    }
    DWORD panels=ge.panels;
    ge.panels=0;
    if(geIntro()){
        if(phase==2 && (panels&3)!=3)geDraw(d,FALSE,0,0,TRUE);
        return;
    }
    if((!rally && !stages) || phase!=2 || d->world>65)return;
    float width=*(float*)0x4b1100,height=*(float*)0x4b1104;
    if(width<1||height<1)return;
    float x=800.f*FIELD(0x61b930)/width,y=600.f*FIELD(0x61b934)/height;
    BOOL over=x>=110 && x<=254 && y>=100 && y<=136;
    BOOL mouse=(GetAsyncKeyState(VK_LBUTTON)&0x8000)!=0;
    BOOL key=(GetAsyncKeyState('G')&0x8000)!=0;
#ifdef RCX_CONTROLS
    mouse=mouse || gamePad.click;
#endif
    BOOL down=key||mouse;
    BOOL pick=!ge.down && (key || (mouse&&over));
    if(rally){
        ge.chosen=FALSE;
        // A one-stage rally must finish after one timed run. Ask the normal
        // menu dispatcher to enter the Single Stage form and scoring mode.
        if(pick && FIELD(0x68ce4c)==0x3d && FIELD(0x61e9d8)==41){
            ge.entering=TRUE;
            FIELD(0x68ce4c)=0x3b;
            FIELD(0x4b33c0)=0x57;
            FIELD(0x61e9c4)=1;
            trace("Georgian Rally: opening the one-stage event");
        }
        ge.down=down;
        geDraw(d,over,x,y,FALSE);
        return;
    }
    if(ge.entering || pick){
        ge.entering=FALSE;
        ge.chosen=TRUE;
        geSelect(2,4);
        trace("Georgia selected at %.0f %.0f",x,y);
    }else if(ge.chosen && (bank!=2 || (mouse && !ge.down && geCountryHit(x,y)))){
        ge.chosen=FALSE;
        geSelect(bank,0);
    }else if(ge.chosen && slot!=4){
        geSelect(2,4);
    }
    ge.down=down;
    geStageControls(ge.chosen);
    geDraw(d,ge.chosen||over,x,y,FALSE);
}
#undef FIELD
