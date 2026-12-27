// Georgian Rally extension for the original and updated 32-bit menu layouts.
#include "layout.h"
// The original game allocates 36 track records. IDs 16 and 17 have no stock courses.
// Keep the original country and stage handlers, including their transition
// to the car screen. This module is compiled only for the separate profile.
typedef void (__fastcall *GePlaySample)(DWORD sample,DWORD flags);
typedef struct {
    GePlaySample playSample;
    IDirect3DTexture8 *button[5]; // two country states, two stage panels, local pointer
    BOOL ready,enabled,second,down,entering;
    unsigned standalone; // verified Georgian records, independent of menu artwork
    int chosen; // zero for stock, otherwise the selected local slot (4 or 5)
    IDirect3DTexture8 *poster[2][3];
    DWORD masked,attempted,panels;
    int lastScreen,lastTrack;
    BOOL prepared,painted,highlight;
    float x,y;
} GeorgianMenu;
static GeorgianMenu ge;
// These live fields are shared between the selector, the loading artwork
// and the explicit Single Stage launch. Addresses differ for each edition.
#define GE_COUNTRY FIELD(RCX_ADDR(0x68ce70,0x672d50))
#define GE_SLOT    FIELD(RCX_ADDR(0x68ce68,0x672d48))
#define GE_TRACK   FIELD(RCX_ADDR(0x61e9bc,0x6079ec))
#define GE_SCREEN  FIELD(RCX_ADDR(0x61e9dc,0x607a0c))
#define GE_PHASE   FIELD(RCX_ADDR(0x61e9c4,0x6079f4))
#define GE_MODE    FIELD(RCX_ADDR(0x68ce4c,0x672d2c))
#define GE_PAGE    FIELD(RCX_ADDR(0x61e9d8,0x607a08))
static void geBeforePointer(Dev*d,int screen);
#include "georgia_art.h"
static void geRelease(void){
    for(int i=0;i<5;i++)FREECOM(ge.button[i]);
    for(int course=0;course<2;course++)
        for(int i=0;i<3;i++)FREECOM(ge.poster[course][i]);
    memset(&ge,0,sizeof(ge));
}
static BOOL geButton(IDirect3DDevice8 *r,int i){
    static const char *names[]={"RCX-Grass\\georgia0.bgra","RCX-Grass\\georgia1.bgra",
                                "RCX-Grass\\georgia-card.bgra","RCX-Grass\\georgia-card2.bgra",
                                "FrontEnd\\MousePointer.tex"};
    int width=i==4?32:i>=2?1024:512, height=i==4?32:i>=2?1024:128;
    FILE *f=fopen(names[i],"rb");
    if(!f)return FALSE;
    if(i==4){
        DWORD h[6];
        if(fread(h,4,6,f)!=6 || h[0]!=0xda7adde || h[1]!=1 || h[2]!=32 || h[3]!=32 ||
           h[4]!=D3DFMT_A8R8G8B8){fclose(f);return FALSE;}
    }
    HRESULT hr=CALL(r,CreateTexture,width,height,1,0,D3DFMT_A8R8G8B8,D3DPOOL_MANAGED,&ge.button[i]);
    D3DLOCKED_RECT b;
    if(FAILED(hr)||FAILED(CALL(ge.button[i],LockRect,0,&b,NULL,0))){
        fclose(f);FREECOM(ge.button[i]);return FALSE;
    }
    BOOL ok=b.pBits && b.Pitch>=width*4;
    for(int j=0;j<height&&ok;++j)
        ok=fread((BYTE*)b.pBits+j*b.Pitch,1,width*4,f)==(size_t)width*4;
    CALL(ge.button[i],UnlockRect,0);
    fclose(f);
    if(!ok)FREECOM(ge.button[i]);
    return ok;
}
// The archive scan marks every file it finds as eligible for automatic
// progression. Records 16 and 17 live directly after Scotland's four stages.
// Validate the six-slot table layout and only reserve our own records.
static unsigned geStandaloneCount(const BYTE *exe){
    // Check table accessor, eligibility test and stage selector before
    // touching either the calendar or the registered widgets.
    if(rcxClassic()){
        if(memcmp(exe+0x58e36,"\x8d\x04\x85\xa8\x68\x4a\x00",7) ||
           memcmp(exe+0x3a84f,"\xba\xe0\xf7\x49\x00",5))return 0;
    }else if(memcmp(exe+0x59d36,"\x8d\x04\x85\x38\x71\x4b\x00",7) ||
             memcmp(exe+0x3c20f,"\xba\x10\x07\x4b\x00",5))return 0;
    if(memcmp(exe+RCX_ADDR(0x59a58,0x58b78),"\x0f\xbe\x40\x1c\x83\xe0\x01",7) ||
       memcmp(exe+RCX_ADDR(0x3c244,0x3a875),"\x8b\x53\x48\x8b\x4b\x50",6) ||
       memcmp(exe+RCX_ADDR(0xb7c2c,0xa739c),"sabaduri1",10))return 0;
    return !memcmp(exe+RCX_ADDR(0xb7c20,0xa7390),"turtlelk2",10)?2:1;
}

static void geSeparateStages(unsigned count){
    // Bit 0 at offset 28 is shared by Next Stage and the course cycling
    // routines. Explicit Single Stage loads resolve the ID and filename
    // directly. Preserve both, plus all other flags, even on a rescan.
    for(unsigned i=0;i<count;i++){
        unsigned flags=RCX_ADDR(0x4b7138,0x4a68a8)+60*(16+i)+28;
        if(FIELD(flags)&1){
            FIELD(flags)&=~1;
            trace("Georgian Rally: excluded course %u from automatic progression",16+i);
        }
    }
}

// Bind Click 2 only if both the Single Stage handler and its mixer stub match.
static GePlaySample geClickHandler(const BYTE *exe){
    const BYTE *stub=exe+RCX_ADDR(0x7fa40,0x7f3d0);
    const char *call=RCX_ADDR("\x8b\x0d\x48\x99\x6b\x00\x33\xd2\xe8\x66\x2f\x04\x00",
                              "\x8b\x0d\x28\xf8\x69\x00\x33\xd2\xe8\xcf\x42\x04\x00");
    if(memcmp(exe+RCX_ADDR(0x3cacd,0x3b0f4),call,13) ||
       memcmp(stub,"\x6a\x00\xe8\xc9\xfd\xff\xff\xc3",8))return NULL;
    return (GePlaySample)stub;
}

static BOOL geLoad(IDirect3DDevice8 *r){
    const BYTE *exe=(const BYTE*)GetModuleHandleA(NULL);
    if((uintptr_t)exe!=0x400000)return FALSE;
    const IMAGE_NT_HEADERS *pe=(const IMAGE_NT_HEADERS*)(exe+((const IMAGE_DOS_HEADER*)exe)->e_lfanew);
    if(!courseLayout(exe,pe->OptionalHeader.SizeOfImage))return FALSE;
    ge.standalone=geStandaloneCount(exe);
    if(!ge.standalone || GetFileAttributesA("Levels\\sabaduri1.rcx")==INVALID_FILE_ATTRIBUTES)return FALSE;
    for(int i=0;i<3;++i)if(!geButton(r,i))return FALSE;
    ge.playSample=geClickHandler(exe);
    geButton(r,4); // Only needed on drivers that convert the cursor texture.
    trace("Georgian Rally: optional course 16 / Sabaduri Forest");
    // Older single-course profiles have neither the new slot nor its card.
    ge.second=ge.standalone==2 &&
        GetFileAttributesA("Levels\\turtlelk2.rcx")!=INVALID_FILE_ATTRIBUTES && geButton(r,3);
    if(ge.second)trace("Georgian Rally: optional course 17 / Turtle Lake Uphill");
    return TRUE;
}
static BOOL geBlit(Dev*d,float frame,float l,float t,float w,float h){
    float x=(d->rw-frame)*.5f+frame*l/800-.5f,y=d->rh*t/600-.5f;
    float xx=x+frame*w/800,yy=y+d->rh*h/600;
    Quad q[4]={{x,y,.5f,1,0,0},{xx,y,.5f,1,1,0},
               {x,yy,.5f,1,0,1},{xx,yy,.5f,1,1,1}};
    return SUCCEEDED(CALL(d->real,DrawPrimitiveUP,D3DPT_TRIANGLESTRIP,2,q,sizeof(Quad)));
}

static BOOL geLayer(Dev*d,BOOL highlight,float mx,float my,BOOL intro,BOOL inScene){
    IDirect3DDevice8*r=d->real;
    DWORD token=0;
    D3DVIEWPORT8 previous;
    if(FAILED(CALL(r,GetViewport,&previous)) ||
       FAILED(CALL(r,CreateStateBlock,D3DSBT_ALL,&token)))return FALSE;
    BOOL ok=FALSE;
    if(inScene || SUCCEEDED(CALL(r,BeginScene))){
        D3DVIEWPORT8 vp={0,0,d->rw,d->rh,0,1};
        CALL(r,SetViewport,&vp);CALL(r,SetVertexShader,D3DFVF_XYZRHW|D3DFVF_TEX1);
        CALL(r,SetPixelShader,0);
#define GS(t,v) CALL(r,SetRenderState,D3DRS_##t,v)
#define GT(t,v) CALL(r,SetTextureStageState,0,D3DTSS_##t,v)
        GS(ZENABLE,FALSE);GS(ZWRITEENABLE,FALSE);GS(ALPHATESTENABLE,FALSE);GS(ALPHABLENDENABLE,TRUE);
        GS(SRCBLEND,D3DBLEND_SRCALPHA);GS(DESTBLEND,D3DBLEND_INVSRCALPHA);
        GS(CULLMODE,D3DCULL_NONE);GS(FOGENABLE,FALSE);GS(LIGHTING,FALSE);
        GS(STENCILENABLE,FALSE);GS(WRAP0,0);GS(COLORWRITEENABLE,15);
        GS(CLIPPLANEENABLE,0);GS(FILLMODE,D3DFILL_SOLID);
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
            ok=TRUE;
        }else{
            ok=geBlit(d,frame,110,100,144,36);
            if(ok && ge.chosen){
                CALL(r,SetTexture,0,(IDirect3DBaseTexture8*)ge.button[ge.chosen==5?3:2]);
                ok=geBlit(d,frame,420,85,360,440);
            }
            // A driver may have converted the pointer and lost its signature.
            // Repaint the same local pointer above the controls at Present.
            if(!inScene && ge.button[4] && ((mx>=99 && mx<=259 && my>=73 && my<=136) ||
                (ge.chosen && mx>=409 && mx<=785 && my>=70 && my<=521))){
                CALL(r,SetTexture,0,(IDirect3DBaseTexture8*)ge.button[4]);
                geBlit(d,frame,mx-13,my,32,32);
            }
        }
        if(!inScene)CALL(r,EndScene);
#undef GS
#undef GT
    }
    CALL(r,ApplyStateBlock,token);CALL(r,DeleteStateBlock,token);
    CALL(r,SetViewport,&previous);
    return ok;
}
static void geDraw(Dev*d,BOOL highlight,float mx,float my,BOOL intro){
    geLayer(d,highlight,mx,my,intro,FALSE);
}
// These fields belong to this version's in-process race and menu data only.
// Controller offsets +48 and +54 mirror the current local course, +50 the
// country bank. Selecting any existing rally returns to ordinary controls.
static void geSelect(int country,int local){
    GE_COUNTRY=FIELD(RCX_ADDR(0x622a08,0x60ba48))=country;
    GE_SLOT=FIELD(RCX_ADDR(0x68ce74,0x672d54))=FIELD(RCX_ADDR(0x622a0c,0x60ba4c))=local;
    GE_TRACK=country*6+local;
}
// The menu uses 800 x 600 design coordinates. A click on empty space
// between countries must not cancel the selection.
static BOOL geCountryHit(float x,float y){
    static const int origin[][2]={{134,166},{144,231},{163,295},{189,359},{225,423},{274,487}};
    for(int i=0;i<6;i++)if(x>=origin[i][0] && x<=origin[i][0]+130 &&
                            y>=origin[i][1] && y<=origin[i][1]+24)return TRUE;
    return FALSE;
}
// The original Stage 1 button launches whichever Georgian tab is active.
// Hide the other three hit targets while the card covers them. Use only the
// current form's registered widgets, never pointers from a previous page.
static void geStageControls(BOOL mask){
    if(!mask && !ge.masked)return;
    const int stageDefs=RCX_ADDR(0x4b0710,0x49f7e0);
    if(FIELD(RCX_ADDR(0x61e524,0x607550))!=stageDefs)return;
    int n=FIELD(RCX_ADDR(0x61e52c,0x607558));
    if(n<4 || n>127)return;
    for(int i=1;i<4;i++){
        uintptr_t def=stageDefs+i*20;
        if(FIELD(RCX_ADDR(0x6b9a40,0x69f920)+4*(n-4+i))!=(int)def)continue;
        uintptr_t item=(uintptr_t)FIELD(def+16);
        if(!item || FIELD(item+0xbc)!=8 || FIELD(item+0xc8)!=FIELD(def+12) ||
           memcmp((const char*)(item+12),"Stage",5)!=0 || *(char*)(item+17)!='1'+i)continue;
        if(mask && (FIELD(item)&2)){
            if(!ge.masked)trace("Georgian Rally: using the Stage 1 launch button");
            ge.masked|=1u<<i;
            FIELD(item)&=~6;
        }else if(!mask && (ge.masked&(1u<<i))){
            FIELD(item)|=2;
            ge.masked&=~(1u<<i);
        }
    }
}
// The two tabs occupy the title row of the card drawn at (420,85).
// Use the same coordinates for a physical mouse and the Xbox menu pointer.
static int geTab(float x,float y){
    if(y<99 || y>135)return 0;
    return x>=439 && x<=594?4:x>=605 && x<=761?5:0;
}
// Read the current sample index on demand. RCX reloads the bank when
// returning to the front end, and owns the audio device and effects volume.
static void geClick(void){
    if(!ge.playSample || !FIELD(RCX_ADDR(0x6824e4,0x668574)))return;
    DWORD sample=FIELD(RCX_ADDR(0x6b9948,0x69f828));
    if(sample<512)ge.playSample(sample,0);
}
static void geChoose(BOOL key,BOOL mouse,BOOL over,float x,float y){
    int bank=GE_COUNTRY,slot=GE_SLOT;
    BOOL click=mouse && !ge.down;
    int tab=click && ge.chosen && ge.second?geTab(x,y):0;
    if(ge.entering || (!ge.down && key) || (click && over) || tab){
        int next=4;
        if(tab)next=tab;
        else if(!ge.entering && key && ge.chosen==4 && ge.second)next=5;
        if(!ge.entering)geClick(); // Rally already played the click on entry.
        ge.entering=FALSE;
        ge.chosen=next;
        geSelect(2,next);
        trace("Georgian Rally: selected stage %d at %.0f %.0f",next-3,x,y);
    }else if(ge.chosen && (bank!=2 || (click && geCountryHit(x,y)))){
        ge.chosen=0;
        geSelect(bank,0);
    }else if(ge.chosen && slot!=ge.chosen){
        // The native Stage 1 widget can temporarily select Scotland's slot 0.
        geSelect(2,ge.chosen);
    }
    ge.down=key||mouse;
}
// Input belongs to one frame. A missed mouse texture or a failed
// in-scene draw can fall back to Present without advancing a held click.
static void gePrepare(Dev*d,int screen){
    BOOL rally=screen==0x58 && FIELD(RCX_ADDR(0x4b2c90,0x4a24a8))==1;
    BOOL stages=screen==0x57 && FIELD(RCX_ADDR(0x4b2c74,0x4a248c))==1;
    if((!rally && !stages) || GE_PHASE!=2 || d->world>65)return;
    const float *dimensions=(const float*)(uintptr_t)RCX_ADDR(0x4b1100,0x4a01d0);
    float width=dimensions[0],height=dimensions[1];
    if(!(width>=1 && height>=1))return;
    float x=800.f*FIELD(RCX_ADDR(0x61b930,0x604b54))/width,y=600.f*FIELD(RCX_ADDR(0x61b934,0x604b58))/height;
    BOOL over=x>=110 && x<=254 && y>=100 && y<=136;
    BOOL mouse=(GetAsyncKeyState(VK_LBUTTON)&0x8000)!=0;
    BOOL key=(GetAsyncKeyState('G')&0x8000)!=0;
#ifdef RCX_CONTROLS
    mouse=mouse || gamePad.click;
#endif
    if(rally){
        BOOL pick=!ge.down && (key || (mouse&&over));
        ge.chosen=0;
        // Both courses are independent timed runs. Use the Single Stage
        // dispatcher and leave the original championship calendar alone.
        if(pick && GE_MODE==0x3d && GE_PAGE==41){
            geClick();
            ge.entering=TRUE;
            GE_MODE=0x3b;
            FIELD(RCX_ADDR(0x4b33c0,0x4a2bdc))=0x57;
            GE_PHASE=1;
            trace("Georgian Rally: opening Single Stage");
        }
        ge.down=key||mouse;
    }else{
        geChoose(key,mouse,over,x,y);
        geStageControls(ge.chosen!=0);
    }
    ge.highlight=ge.chosen||over;
    ge.x=x;ge.y=y;
    ge.prepared=TRUE;
}

// SetTexture is about to bind the game's own pointer. Draw into the
// existing scene, restoring the state before RCX submits the pointer.
static void geBeforePointer(Dev*d,int screen){
    gePrepare(d,screen);
    if(ge.prepared)
        ge.painted=geLayer(d,ge.highlight,ge.x,ge.y,FALSE,TRUE);
}
static void gePresent(Dev*d){
    if(!ge.ready){ge.ready=TRUE;ge.enabled=geLoad(d->real);}
    geSeparateStages(ge.standalone);
    if(!ge.enabled)return;
    int screen=GE_SCREEN, phase=GE_PHASE, bank=GE_COUNTRY;
    int slot=GE_SLOT, track=GE_TRACK;
    if(screen!=0x57)ge.masked=0;
    if(screen==0x42)ge.chosen=ge.entering=FALSE;
    if(ge.lastScreen!=screen || (screen!=0x57 && screen!=0x58 && ge.lastTrack!=track)){
        trace("Menu %x phase %d / %d:%d track %d / mode %x fed %d",screen,phase,bank,slot,track,GE_MODE,GE_PAGE);
        ge.lastScreen=screen;ge.lastTrack=track;
    }
    DWORD panels=ge.panels;
    ge.panels=0;
    if(geIntro()){
        DWORD pair=geCourse()==1?0x18u:3u;
        if(phase==2 && (panels&pair)!=pair)geDraw(d,FALSE,0,0,TRUE);
    }else{
        if(!ge.prepared)gePrepare(d,screen);
        if(ge.prepared && !ge.painted)geDraw(d,ge.highlight,ge.x,ge.y,FALSE);
    }
    ge.prepared=ge.painted=FALSE;
}
#undef GE_COUNTRY
#undef GE_SLOT
#undef GE_TRACK
#undef GE_SCREEN
#undef GE_PHASE
#undef GE_MODE
#undef GE_PAGE
