// Run from the Data folder of a Georgian Rally test profile (--legacy for
// Sabaduri only) or use --logic without any game data or Direct3D device.
// Never present a frame or access the game's real menu fields.
#define CHECK(expr) do { if(!(expr)){fprintf(stderr,"%s failed at line %d\n",#expr,__LINE__);exit(1);} } while(0)
#ifndef RCX_GEORGIA
#define RCX_GEORGIA
#endif
static int *testField(unsigned address);
#ifndef RCX_TEST_CLASSIC
#define RCX_TEST_CLASSIC 0
#endif
#define FIELD(address) (*testField(address))
#include "renderer/rcx.c"

static int testScreen=0x51,testCountry=2,testSlot=0;
static int testTrack,testActiveSlot,testRecordSlot,testMenuCountry;
static int testFlags[36];
static int audioReady=1,clickSample=31,clickCount;
static void __fastcall countClick(DWORD sample,DWORD flags){
    CHECK(sample==(DWORD)clickSample && !flags);
    ++clickCount;
}
static int *testField(unsigned address){
    const unsigned flags=RCX_TEST_CLASSIC?0x4a68c4:0x4b7154;
    if(address>=flags && address<flags+60*36 && (address-flags)%60==0)
        return &testFlags[(address-flags)/60];
    switch(address){
#if RCX_TEST_CLASSIC
        case 0x668574:return &audioReady;
        case 0x69f828:return &clickSample;
        case 0x607a0c:return &testScreen;
        case 0x672d50:return &testCountry;
        case 0x672d48:return &testSlot;
        case 0x6079ec:return &testTrack;
        case 0x672d54:return &testActiveSlot;
        case 0x60ba4c:return &testRecordSlot;
        case 0x60ba48:return &testMenuCountry;
#else
        case 0x6824e4:return &audioReady;
        case 0x6b9948:return &clickSample;
        case 0x61e9dc:return &testScreen;
        case 0x68ce70:return &testCountry;
        case 0x68ce68:return &testSlot;
        case 0x61e9bc:return &testTrack;
        case 0x68ce74:return &testActiveSlot;
        case 0x622a0c:return &testRecordSlot;
        case 0x622a08:return &testMenuCountry;
#endif
        default:fprintf(stderr,"Unexpected menu field %x\n",address);exit(1);
    }
}
#define OK(call) do { HRESULT hr=(call); if(FAILED(hr)){fprintf(stderr,"%s: %08lx\n",#call,hr);exit(1);} } while(0)

static void checkSlot(int expected){
    CHECK(testCountry==2 && testMenuCountry==2 && testTrack==12+expected);
    CHECK(testSlot==expected && testActiveSlot==expected && testRecordSlot==expected);
    CHECK(ge.chosen==expected);
}
static void checkSelection(void){
    ge.enabled=TRUE;
    geClick(); // Unsupported build has no playback callback.
    ge.playSample=countClick;
    audioReady=0;geClick();audioReady=1;
    clickSample=-1;geClick();clickSample=512;geClick();
    clickSample=31;
    CHECK(!clickCount);
    geSelect(2,0);
    geChoose(FALSE,TRUE,FALSE,680,117);checkSlot(0); // hidden tab
    geChoose(FALSE,FALSE,FALSE,0,0);
    geChoose(FALSE,FALSE,TRUE,180,118); // hover
    CHECK(!clickCount);
    geChoose(FALSE,TRUE,TRUE,180,118);checkSlot(4);
    geChoose(FALSE,TRUE,TRUE,180,118);
    CHECK(clickCount==1);
    geChoose(FALSE,FALSE,FALSE,0,0);
    geChoose(TRUE,FALSE,FALSE,0,0);checkSlot(4); // old one-stage profile
    CHECK(clickCount==2);
    ge.second=TRUE;
    clickSample=47; // RCX can reload the bank between visits.
    geChoose(FALSE,FALSE,FALSE,0,0);
    geChoose(TRUE,FALSE,FALSE,0,0);checkSlot(5);
    geChoose(TRUE,FALSE,FALSE,0,0);checkSlot(5); // held G
    CHECK(clickCount==3);
    geChoose(FALSE,FALSE,FALSE,0,0);
    geChoose(TRUE,FALSE,FALSE,0,0);checkSlot(4);
    geChoose(FALSE,FALSE,FALSE,0,0);
    geChoose(FALSE,TRUE,FALSE,680,117);checkSlot(5);
    geChoose(FALSE,TRUE,FALSE,500,117);checkSlot(5); // held click
    CHECK(clickCount==5);
    geChoose(FALSE,FALSE,FALSE,0,0);
    geSelect(2,0);
    geChoose(FALSE,TRUE,FALSE,528,448);checkSlot(5); // native launch hotspot
    CHECK(clickCount==5);
    geChoose(FALSE,FALSE,FALSE,0,0);
    geChoose(FALSE,TRUE,FALSE,500,117);checkSlot(4);
    CHECK(clickCount==6);
    geChoose(FALSE,FALSE,FALSE,0,0);
    geChoose(FALSE,TRUE,FALSE,183,300);checkSlot(0); // return to Scotland
    geChoose(FALSE,FALSE,FALSE,0,0);
    ge.entering=TRUE;
    geChoose(FALSE,FALSE,FALSE,0,0);checkSlot(4);
    testCountry=3;
    geChoose(FALSE,FALSE,FALSE,0,0);
    CHECK(!ge.chosen && testTrack==18 && testSlot==0);
    CHECK(clickCount==6); // no extra clicks on stock picks or automatic entry
    CHECK(geTab(439,99)==4 && geTab(594,135)==4 && !geTab(600,117));
    CHECK(geTab(605,99)==5 && geTab(761,135)==5 && !geTab(528,448) && !geTab(501,175));
    testCountry=2;
    geRelease();
}
static void checkRallyCalendar(void){
    // Simulate RCX discovering four original archives per rally, plus
    // both Georgian files at the end of the Scottish bank. Exercise the
    // Present path without artwork so it cannot depend on the menu.
    ge.ready=TRUE;
    for(int id=0;id<36;id++)testFlags[id]=0x52 | (id%6<4 || id==16 || id==17);
    gePresent(NULL);
    CHECK(testFlags[16]==0x53 && testFlags[17]==0x53); // unrecognised layout
    ge.standalone=1;
    gePresent(NULL);
    CHECK(testFlags[16]==0x52 && testFlags[17]==0x53); // legacy Sabaduri only
    ge.standalone=2;
    for(int scan=0;scan<2;scan++){
        testFlags[16]|=1;testFlags[17]|=1;
        gePresent(NULL);
        for(int country=0;country<6;country++){
            int next=0;
            while(next<6 && (testFlags[6*country+next]&1))next++;
            CHECK(next==4);
            for(int slot=0;slot<6;slot++)
                CHECK(testFlags[6*country+slot]==(0x52 | (slot<4)));
        }
        // Both explicit selections still use their original record IDs.
        ge.second=TRUE;
        geChoose(TRUE,FALSE,FALSE,0,0);checkSlot(4);
        geChoose(FALSE,FALSE,FALSE,0,0);
        geChoose(TRUE,FALSE,FALSE,0,0);checkSlot(5);
        geChoose(FALSE,FALSE,FALSE,0,0);
        gePresent(NULL);
        CHECK(!(testFlags[16]&1) && !(testFlags[17]&1));
    }
    geSelect(2,0);
    geRelease();
    puts("Passed four-stage calendars, archive rescans and explicit Georgian stage selection.");
}
static void checkScenery(void){
    DWORD stock=0;
    for(UINT bank=0;bank<6;bank++)for(UINT slot=0;slot<6;slot++){
        DWORD mask=courseMask(bank,slot);
        if(slot<4){
            CHECK(mask && !(mask&stock));
            stock|=mask;
        }else if(bank==2)CHECK(mask==(1u<<(20+slot)));
        else CHECK(!mask);
    }
    CHECK(stock==0xffffff && !courseMask(6,0) && !courseMask(2,6));
    static Verge v;
    // Rally keeps the selected pair and front-end track while the level
    // loader advances. These are the file numbers in RCX-Grass, one-based.
    static const int first[]={5,21,13,9,1,17};
    for(int country=0;country<6;country++){
        geSelect(country,0);
        for(int stage=0;stage<4;stage++){
            testScreen=0x4a; // between stages
            CHECK(!racingCourse());
            testSlot=stage&~1;
            testActiveSlot=stage;
            testScreen=4;
            DWORD expected=1u<<(first[country]+stage-1);
            v.racing=racingCourse();
            CHECK(v.racing==expected);
            v.bound=0; // downsampled or otherwise unrecognised terrain
            CHECK(terrainBatch(&v,0x242,4) && v.choices==expected);
            v.bound=0xffffff; // shared by stock stages
            CHECK(terrainBatch(&v,0x242,4) && v.choices==expected);
            v.bound=expected;
            CHECK(terrainBatch(&v,0x242,4) && v.choices==expected);
            if(stage){
                v.bound=expected>>1;
                CHECK(!terrainBatch(&v,0x242,4));
            }
            testScreen=0x41;
            CHECK(racingCourse()==expected);
        }
    }
    testActiveSlot=-1;
    CHECK(!racingCourse());
    v.racing=0;v.bound=0x102000;v.choices=(1u<<26)-1;
    CHECK(!terrainBatch(&v,0x242,8)); // Scottish 2 or Welsh 1
    v.bound=0x2000;
    CHECK(terrainBatch(&v,0x242,9) && v.choices==0x2000);
    geSelect(2,0);
    testScreen=0x51;
    puts("Passed four-stage Rally transitions for all six countries and terrain fallback.");
    for(DWORD route=SABADURI;route<=TURTLE_LAKE;route<<=1){
        v.racing=route;v.bound=GEORGIA_MASK;v.choices=0;
        CHECK(terrainBatch(&v,0x142,0) && v.choices==route);
        v.bound=0;v.choices=0;
        CHECK(!terrainBatch(&v,0x142,4)); // don't draw under the car transform
        CHECK(terrainBatch(&v,0x242,4) && v.choices==route);
        v.racing=0;v.bound=GEORGIA_MASK;v.choices=(1u<<26)-1;
        CHECK(!terrainBatch(&v,0x142,0));
        v.bound=route;
        CHECK(terrainBatch(&v,0x142,0) && v.choices==route);
    }
}
static void checkTexture(Dev *d, const char *path,int expected){
    FILE *f=fopen(path,"rb");CHECK(f);
    DWORD header[6];
    CHECK(fread(header,sizeof(DWORD),6,f)==6 && header[4]==21 && header[5]>=3);
    for(int lod=0;lod<3;lod++){
        UINT w=header[2]>>lod,h=header[3]>>lod;
        IDirect3DTexture8 *t=NULL;
        OK(CALL(d->real,CreateTexture,w,h,1,0,D3DFMT_A8R8G8B8,D3DPOOL_MANAGED,&t));
        D3DLOCKED_RECT b;
        OK(CALL(t,LockRect,0,&b,NULL,0));
        for(UINT row=0;row<h;row++)
            CHECK(fread((BYTE*)b.pBits+row*b.Pitch,4,w,f)==w);
        OK(CALL(t,UnlockRect,0));
        IDirect3DBaseTexture8 *base=(IDirect3DBaseTexture8*)t;
        if(expected==3){
            CHECK(gePanel(base)==3 && gePanel(base)==3);
            FREECOM(t);
            continue;
        }
        for(int pass=0;pass<2;pass++){
            for(testSlot=0;testSlot<4;testSlot++)
                CHECK(!geIntro() && geTexture(d,base)==base);
            for(testSlot=4;testSlot<=5;testSlot++){
                BOOL available=testSlot==4 || ge.second;
                CHECK(geIntro()==available);
                IDirect3DBaseTexture8 *s=geTexture(d,base);
                if(expected<0 || !available)CHECK(s==base);
                else CHECK(s && s!=base && s==(IDirect3DBaseTexture8*)ge.poster[testSlot-4][expected]);
                testScreen=0x57;
                CHECK(!geIntro() && geTexture(d,base)==(expected==2?s:base));
                testScreen=0x51;
            }
            testSlot=ge.second?5:4;
            testCountry=3;
            CHECK(!geIntro() && geTexture(d,base)==base);
            testCountry=2;
            testScreen=4;
            CHECK(!geIntro() && geTexture(d,base)==base);
            testScreen=0x51;
        }
        FREECOM(t);
    }
    fclose(f);
}

static DWORD sample(D3DLOCKED_RECT b,UINT w,UINT h,float u,float v){
    int x=(int)(w*.5f+(u-400)*h/600),y=(int)(v*h/600);
    return ((DWORD*)((BYTE*)b.pBits+y*b.Pitch))[x]&0xffffff;
}
static void checkMenu(Dev *d,UINT w,UINT h){
    IDirect3DDevice8 *r=d->real;
    IDirect3DSurface8 *dst=NULL,*before=NULL;
    OK(CALL(r,GetRenderTarget,&before));
    OK(CALL(r,CreateRenderTarget,w,h,D3DFMT_X8R8G8B8,D3DMULTISAMPLE_NONE,TRUE,&dst));
    OK(CALL(r,SetRenderTarget,dst,NULL));
    d->rw=w;d->rh=h;d->classicMenu=TRUE;
    D3DVIEWPORT8 vp={(w-h*4/3)/2,0,h*4/3,h,0,1},after;
    OK(CALL(r,SetViewport,&vp));
    for(int stage=4;stage<=5;stage++){
        ge.chosen=stage;
        OK(CALL(r,Clear,0,NULL,D3DCLEAR_TARGET,0xfffe01fd,1.f,0));
        OK(CALL(r,BeginScene));
        CHECK(geLayer(d,TRUE,500,118,FALSE,TRUE));
        OK(CALL(r,GetViewport,&after));
        CHECK(!memcmp(&vp,&after,sizeof(vp)));
        OK(CALL(r,EndScene));
        OK(CALL(r,SetRenderTarget,before,NULL));
        D3DLOCKED_RECT b;
        OK(CALL(dst,LockRect,&b,NULL,D3DLOCK_READONLY));
        // Transparent between tabs, between stock windows and outside
        // the country button. Both description windows are opaque blue.
        CHECK(sample(b,w,h,600,117)==0xfe01fd);
        CHECK(sample(b,w,h,520,286)==0xfe01fd);
        CHECK(sample(b,w,h,184,143)==0xfe01fd);
        CHECK(sample(b,w,h,140,118)!=0xfe01fd);
        CHECK(sample(b,w,h,750,210)==0x0089cd);
        CHECK(sample(b,w,h,606,395)==0x0089cd);
        CHECK(sample(b,w,h,528,448)!=0xfe01fd);
        // The selected oval has a blue highlight and the other is silver.
        CHECK(((sample(b,w,h,512,108)>>16)<80)==(stage==4));
        CHECK(((sample(b,w,h,680,108)>>16)<80)==(stage==5));
        OK(CALL(dst,UnlockRect));
        OK(CALL(r,SetRenderTarget,dst,NULL));
        OK(CALL(r,SetViewport,&vp));
        CHECK(geLayer(d,TRUE,180,118,FALSE,FALSE)); // converted-cursor fallback
    }
    OK(CALL(r,SetRenderTarget,before,NULL));
    FREECOM(dst);FREECOM(before);
    ge.chosen=0;
    printf("%u x %u: Georgian menu colours, transparency, selection and viewport passed.\n",w,h);
}

static DWORD checkDraw(Dev *d,UINT w,UINT h){
    IDirect3DDevice8 *r=d->real;
    IDirect3DSurface8 *dst=NULL,*before=NULL;
    OK(CALL(r,GetRenderTarget,&before));
    OK(CALL(r,CreateRenderTarget,w,h,D3DFMT_X8R8G8B8,D3DMULTISAMPLE_NONE,TRUE,&dst));
    OK(CALL(r,SetRenderTarget,dst,NULL));
    d->rw=w;d->rh=h;
    D3DVIEWPORT8 vp={0,0,w,h,0,1};
    OK(CALL(r,SetViewport,&vp));
    OK(CALL(r,Clear,0,NULL,D3DCLEAR_TARGET,0xfffe01fd,1.f,0));
    OK(CALL(r,BeginScene));
    OK(CALL(r,SetVertexShader,D3DFVF_XYZRHW|D3DFVF_TEX1));
    OK(CALL(r,SetRenderState,D3DRS_ZENABLE,FALSE));
    OK(CALL(r,SetRenderState,D3DRS_CULLMODE,D3DCULL_NONE));
    OK(CALL(r,SetTextureStageState,0,D3DTSS_COLOROP,D3DTOP_SELECTARG1));
    OK(CALL(r,SetTextureStageState,0,D3DTSS_COLORARG1,D3DTA_TEXTURE));
    geStill(d,h*4.f/3);
    OK(CALL(r,EndScene));
    OK(CALL(r,SetRenderTarget,before,NULL));
    D3DLOCKED_RECT rect;
    OK(CALL(dst,LockRect,&rect,NULL,D3DLOCK_READONLY));
    unsigned painted[2]={0};
    DWORD digest=2166136261u;
    for(UINT y=0;y<h;y++){
        DWORD *pixels=(DWORD*)((BYTE*)rect.pBits+y*rect.Pitch);
        for(UINT x=0;x<w;x++){
            float dx=fabsf((int)x+.5f-w*.5f)-h*256.f/600.f;
            float dy=max(h*164.f/600.f-y-.5f,y+.5f-h*435.f/600.f);
            BOOL draw=(pixels[x]&0xffffff)!=0xfe01fd;
            if(dx>1 || dy>1)CHECK(!draw);
            if(dx<-1 && dy<-1)CHECK(draw);
            painted[x>=w/2]+=draw;
            if(draw)digest=(digest^(pixels[x]&0xffffff))*16777619u;
        }
    }
    CHECK(painted[0]==painted[1] && painted[0]>100000);
    printf("%u x %u: painted %u pixels on each half, no seam or overflow.\n",w,h,painted[0]);
    OK(CALL(dst,UnlockRect));
    FREECOM(dst);FREECOM(before);
    return digest;
}
// Check a generated launcher as data. Use -DRCX_TEST_CLASSIC=1 for retail.
static void checkLauncher(const char *path){
    size_t size=RCX_TEST_CLASSIC?770048:851968;
    BYTE *exe=malloc(size);
    FILE *f=fopen(path,"rb");
    CHECK(exe && f && fread(exe,1,size,f)==size && fgetc(f)==EOF);
    fclose(f);
    const IMAGE_DOS_HEADER *dos=(const IMAGE_DOS_HEADER*)exe;
    CHECK(dos->e_magic==IMAGE_DOS_SIGNATURE && (size_t)dos->e_lfanew<=size-sizeof(IMAGE_NT_HEADERS));
    const IMAGE_NT_HEADERS *pe=(const IMAGE_NT_HEADERS*)(exe+dos->e_lfanew);
    CHECK(pe->Signature==IMAGE_NT_SIGNATURE);
    CHECK(courseLayout(exe,pe->OptionalHeader.SizeOfImage));
    CHECK(geStandaloneCount(exe)==2);
    CHECK(geClickHandler(exe)==(GePlaySample)(exe+(RCX_TEST_CLASSIC?0x7f3d0:0x7fa40)));
    exe[RCX_TEST_CLASSIC?0x3b0f4:0x3cacd]^=1;
    CHECK(!geClickHandler(exe));
    exe[RCX_TEST_CLASSIC?0xa7390:0xb7c20]='s';
    CHECK(geStandaloneCount(exe)==1);
    exe[RCX_TEST_CLASSIC?0x58e36:0x59d36]^=1;
    CHECK(!geStandaloneCount(exe));
    free(exe);
    puts("Passed Georgian stage table, menu and sound checks on the supplied launcher.");
}
int main(int argc,char **argv){
    checkSelection();
    checkRallyCalendar();
    checkScenery();
    puts("Passed Georgian tabs, selection sound events, keyboard, launch hotspot, stock selection and course masks.");
    if(argc==2 && !strcmp(argv[1],"--logic"))return 0;
    if(argc==3 && !strcmp(argv[1],"--launcher")){checkLauncher(argv[2]);return 0;}
    CHECK(argc==1 || (argc==2 && !strcmp(argv[1],"--legacy")));
    HWND window=CreateWindowA("STATIC","Intro test",WS_POPUP,0,0,64,64,NULL,NULL,GetModuleHandleA(NULL),NULL);
    CHECK(window);
    IDirect3D8 *api=Direct3DCreate8(D3D_SDK_VERSION);CHECK(api);
    D3DDISPLAYMODE mode;
    OK(CALL(api,GetAdapterDisplayMode,D3DADAPTER_DEFAULT,&mode));
    D3DPRESENT_PARAMETERS pp={0};
    pp.Windowed=TRUE;pp.SwapEffect=D3DSWAPEFFECT_DISCARD;pp.hDeviceWindow=window;
    pp.BackBufferFormat=mode.Format;pp.BackBufferWidth=pp.BackBufferHeight=64;
    Dev d={0};
    OK(CALL(api,CreateDevice,0,D3DDEVTYPE_HAL,window,D3DCREATE_SOFTWARE_VERTEXPROCESSING,&pp,&d.real));
    ge.enabled=TRUE;ge.second=argc==1;
    for(int i=0;i<3+ge.second;i++)CHECK(geButton(d.real,i));
    checkTexture(&d,"FrontEnd\\stagescot 1.tex",0);
    checkTexture(&d,"FrontEnd\\stagescot 2.tex",1);
    checkTexture(&d,"FrontEnd\\Tracks\\RallyScotland.tex",2);
    checkTexture(&d,"FrontEnd\\stagewales 1.tex",-1);
    CHECK(ge.panels==(ge.second?63:7));
    puts("Passed original and cached bindings, 3 mip levels, Scotland, Georgia, Wales and race state.");
    if(ge.second){
        CHECK(geButton(d.real,4));
        checkTexture(&d,"FrontEnd\\MousePointer.tex",3);
        checkMenu(&d,3440,1440);
        checkMenu(&d,3840,2160);
    }
    testSlot=4;
    DWORD wide=checkDraw(&d,3440,1440),uhd=checkDraw(&d,3840,2160);
    if(ge.second){
        testSlot=5;
        CHECK(checkDraw(&d,3440,1440)!=wide);
        CHECK(checkDraw(&d,3840,2160)!=uhd);
    }
    geRelease();
    FREECOM(d.real);FREECOM(api);DestroyWindow(window);
    return 0;
}
