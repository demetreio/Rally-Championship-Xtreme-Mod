// From the repo root: zig cc -target x86-windows-gnu -O2 work/check_controls.c -o work/installer_scratch/check_controls.exe
// Add -DRCX_TEST_CLASSIC=1 to run the same checks against the original edition.
// Run that executable from any directory. No game, INI files or hardware needed.
#include <windows.h>
#include <xinput.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(expr) do { if(!(expr)){fprintf(stderr,"%s failed at line %d\n",#expr,__LINE__);exit(1);} } while(0)

static BYTE image[0x690000],asyncKeys[256];
static DWORD ticks,foreground=1,connected;
static BOOL minimized;
static XINPUT_STATE slots[4];

static DWORD WINAPI readSlot(DWORD index,XINPUT_STATE *state){
    CHECK(index<4);
    if(!(connected&(1u<<index)))return ERROR_DEVICE_NOT_CONNECTED;
    *state=slots[index];
    return ERROR_SUCCESS;
}
static int setting(const char *group,const char *name,int def,const char *file){
    if(strcmp(file,"custom"))return def;
    static const struct { const char *group,*name; int value; } settings[]={
        {"Controller","Rumble",0},{"Controller","Keyboard",1},{"Controller","Player",3},{"Controller","Sensitivity",150},
        {"Controller","Deadzone",51},{"Pad","Handbrake",13},{"Pad","Brake",0},
        {"Pad","ShiftDown",25},{"Keys","Accelerate",'W'},{"Keys","Brake",0},{"Keys","Pause",255}
    };
    for(unsigned i=0;i<sizeof(settings)/sizeof(*settings);i++)
        if(!strcmp(group,settings[i].group) && !strcmp(name,settings[i].name))return settings[i].value;
    return def;
}
#define RCX_FIELD(t,a) (*(t*)(image+(a)))
#define GetPrivateProfileIntA setting
#define MapVirtualKeyA(key,mode) ((key)=='W'?0x11:(key)==VK_UP?0xe048:0)
#define GetAsyncKeyState(key) (asyncKeys[key]?0x8000:0)
#define GetTickCount() ticks
#define GetForegroundWindow() ((HWND)1)
#define GetWindowThreadProcessId(hwnd,pid) (*(pid)=foreground)
#define GetCurrentProcessId() 1
#define IsIconic(hwnd) minimized
#define trace(...) ((void)0)
// Use the synthetic address space and drive the stall timer deterministically.
#define RCX_TEST_VEHICLE
static BOOL vehicleLayout(void){return TRUE;}
static BOOL vehicleReadable(DWORD a,DWORD bytes){return a>=0x10000 && a<=sizeof(image)-bytes;}
static BOOL failTimer;
#define CreateTimerQueueTimer(timer,queue,fn,arg,due,period,flags) (!failTimer && (*(timer)=(HANDLE)1))
#define DeleteTimerQueueTimer(queue,timer,wait) ((void)0)
#include "renderer/controls.h"

#define DEVICE(i) (RCX_ADDR(0x6118c0,0x5faae0)+0x280*(i))
#define BOUND(i) RCX_FIELD(DWORD,RCX_ADDR(0x61b8c8,0x604ae8)+4*(i))
#define OWN ((DWORD)(uintptr_t)&gamePad.device)
#define RAW(i) RCX_FIELD(BYTE,0x200000+(i))
#define MOUSE RCX_FIELD(BYTE,0x210000)
#define NATIVE(i) RCX_FIELD(BYTE,0x220000+(i))
#define DIR(i) RCX_FIELD(BYTE,RCX_ADDR(0x61b8c0,0x604ae0)+(i))
#define PX RCX_FIELD(int,RCX_ADDR(0x61b930,0x604b54))
#define PY RCX_FIELD(int,RCX_ADDR(0x61b934,0x604b58))
#define SCREEN RCX_FIELD(int,RCX_ADDR(0x61e9dc,0x607a0c))
#define PAUSE RCX_FIELD(int,RCX_ADDR(0x6260d4,0x60c1d0))
#define BUTTON(i) gamePad.buttons[i]
#define N_ACTIONS RCX_ADDR(18,19)
#define PAUSE_ACTION RCX_ADDR(15,16)
#define PEDAL_ACTION RCX_ADDR(16,17)

static void devices(void){
    RCX_FIELD(DWORD,RCX_ADDR(0x6118bc,0x5faadc))=4;
    RCX_FIELD(DWORD,RCX_ADDR(0x4a8130,0x497140))=0;
    RCX_FIELD(DWORD,RCX_ADDR(0x4a8134,0x497144))=1;
    RCX_FIELD(float,RCX_ADDR(0x4b1100,0x4a01d0))=3440;
    RCX_FIELD(float,RCX_ADDR(0x4b1104,0x4a01d4))=1440;
    RCX_FIELD(DWORD,RCX_ADDR(0x6118b4,0x5faad4))=RCX_ADDR(0x61b8c0,0x604ae0);
    RCX_FIELD(DWORD,RCX_ADDR(0x611890,0x5faab0))=4;
    for(int i=0;i<4;i++){ // raw keyboard and mouse, mapped keyboard and legacy pad
        DWORD dev=DEVICE(i);
        RCX_FIELD(BYTE,dev)=i<2?1:5;
        RCX_FIELD(BYTE,dev+1)=i==1?2:0;
        RCX_FIELD(WORD,dev+2)=i==0?256:i==1?20:4*N_ACTIONS;
        RCX_FIELD(BYTE,dev+0x28)=i==2?0x13:0x15;
        RCX_FIELD(DWORD,dev+0x258)=i==0?256:i==1?8:N_ACTIONS;
        RCX_FIELD(DWORD,dev+0x27c)=0x200000+i*0x10000;
    }
    for(int i=0;i<N_ACTIONS;i++)BOUND(i)=DEVICE(2);
    BOUND(0)=DEVICE(3);
    padReady=TRUE;
    padGetState=readSlot;
}

static void checkSelection(void){
    PadList list={0};
    XINPUT_GAMEPAD p;
    PadConfig c;
    padLoad(&c,"default");
    CHECK(c.enabled && c.rumble==.75f && !c.custom && !c.player && c.key[PAD_GAS]==VK_UP && c.key[PAD_PAUSE]=='P');
    CHECK(!padRead(&list,readSlot,&c,0,&p));
    connected=5;
    slots[2].Gamepad.wButtons=XINPUT_GAMEPAD_B;
    CHECK(!padRead(&list,readSlot,&c,999,&p)); // empty slots have a one-second retry
    CHECK(padRead(&list,readSlot,&c,1000,&p)==3 && p.wButtons==XINPUT_GAMEPAD_B);
    slots[0].dwPacketNumber++;
    slots[0].Gamepad.sThumbLX=100;
    CHECK(padRead(&list,readSlot,&c,1016,&p)==3);
    slots[0].dwPacketNumber++;
    slots[0].Gamepad.bRightTrigger=255;
    CHECK(padRead(&list,readSlot,&c,1032,&p)==1 && p.bRightTrigger==255);
    CHECK(padRead(&list,readSlot,&c,1048,&p)==1);
    padLoad(&c,"custom");
    CHECK(c.player==3 && c.rumble==0 && c.custom && c.pad[PAD_DOWN]==13 && c.key[PAD_PAUSE]=='P');
    CHECK(padRead(&list,readSlot,&c,1064,&p)==3);
    connected=1;
    CHECK(!padRead(&list,readSlot,&c,1080,&p) && !p.wButtons && !p.bRightTrigger);
    c.player=0;
    CHECK(padRead(&list,readSlot,&c,1096,&p)==1);
    c.enabled=0;
    CHECK(!padRead(&list,readSlot,&c,1112,&p) && !p.bRightTrigger);
}

static void frame(XINPUT_GAMEPAD input){
    slots[0].Gamepad=input;
    slots[0].dwPacketNumber++;
    ticks+=16;
    padPoll();
}
static void press(WORD buttons){frame((XINPUT_GAMEPAD){.wButtons=buttons});}

static void checkDriving(void){
    SCREEN=4;
    padLoad(&padConfig,"default");
    frame((XINPUT_GAMEPAD){.sThumbLX=-4900,.bRightTrigger=12});
    CHECK(gamePad.mode==PAD_RACE && BOUND(0)==OWN && BOUND(PEDAL_ACTION)==OWN && BOUND(3)==OWN && BOUND(5)==OWN);
    CHECK(gamePad.axes[0]==0x80002000 && gamePad.axes[PEDAL_ACTION]==0x80002000);
    // Camera, pause, pedals and wheel change follow the extra retail
    // Reset Car binding. No controller press should replace Reset Car.
    press(XINPUT_GAMEPAD_RIGHT_SHOULDER|XINPUT_GAMEPAD_BACK);
    CHECK(BUTTON(RCX_ADDR(13,14))==3 && BUTTON(RCX_ADDR(17,18))==3);
    CHECK(BOUND(RCX_ADDR(17,18))==OWN);
    if(rcxClassic())CHECK(BOUND(13)==DEVICE(2) && !BUTTON(13));
    press(XINPUT_GAMEPAD_LEFT_SHOULDER);
    CHECK(BUTTON(RCX_ADDR(14,15))==3 && !BUTTON(RCX_ADDR(13,14)));
    NATIVE(PAUSE_ACTION)=1;
    press(0);
    CHECK(BUTTON(PAUSE_ACTION)==3);
    NATIVE(PAUSE_ACTION)=0;
    press(0);
    // A slow ramp must produce a large enough first delta for the game.
    frame((XINPUT_GAMEPAD){.sThumbLX=5500,.bRightTrigger=18});
    CHECK(gamePad.axes[0]==0x80002000 && gamePad.axes[PEDAL_ACTION]==0x80002000);
    frame((XINPUT_GAMEPAD){.sThumbLX=5530,.bRightTrigger=19});
    CHECK(gamePad.axes[0]>0x800020a4 && gamePad.axes[PEDAL_ACTION]<0x80001f5c);
    XINPUT_GAMEPAD half={.sThumbLX=16384,.bRightTrigger=128};
    NATIVE(1)=NATIVE(4)=1;
    frame(half);
    CHECK(gamePad.axes[0]==0x80002000 && gamePad.axes[PEDAL_ACTION]==0x80002000);
    NATIVE(1)=NATIVE(4)=0;
    frame(half);
    CHECK(gamePad.axes[0]>0x80002d00 && gamePad.axes[0]<0x80002e00);
    CHECK(gamePad.axes[PEDAL_ACTION]>0x80001000 && gamePad.axes[PEDAL_ACTION]<0x80001100);
    frame((XINPUT_GAMEPAD){.sThumbLX=-32768,.bRightTrigger=255});
    CHECK(gamePad.axes[0]==0x80000000 && gamePad.axes[PEDAL_ACTION]==0x80000000);
    frame((XINPUT_GAMEPAD){.sThumbLX=32767,.bLeftTrigger=255});
    CHECK(gamePad.axes[0]==0x80004000 && gamePad.axes[PEDAL_ACTION]==0x80004000);
    NATIVE(1)=1;
    press(XINPUT_GAMEPAD_A|XINPUT_GAMEPAD_Y);
    CHECK(BUTTON(1)==3 && BUTTON(9)==3 && BUTTON(10)==3);
    BUTTON(9)&=~2; // The game consumes the edge and retains the held bit.
    NATIVE(1)=0;
    press(XINPUT_GAMEPAD_A);
    CHECK(!BUTTON(1) && BUTTON(9)==1 && !BUTTON(10));
    press(0);
    CHECK(!BUTTON(9));
    padLoad(&padConfig,"custom");
    padConfig.player=1;
    frame((XINPUT_GAMEPAD){.sThumbLX=26000,.bLeftTrigger=255,.wButtons=XINPUT_GAMEPAD_X});
    CHECK(gamePad.axes[0]==0x80004000 && gamePad.axes[PEDAL_ACTION]==0x80002000 && BUTTON(9)==3);
    press(XINPUT_GAMEPAD_A);
    CHECK(!BUTTON(9));
    padLoad(&padConfig,"default");
    connected=0;
    press(XINPUT_GAMEPAD_A);
    CHECK(!BOUND(0) && BOUND(9)==DEVICE(2) && !BUTTON(9));
    connected=1;
    ticks+=1000;
    press(0);
    CHECK(BOUND(9)==OWN);
}

static void checkMenus(void){
    press(XINPUT_GAMEPAD_START);
    CHECK(BUTTON(PAUSE_ACTION)==3);
    PAUSE=1;
    press(XINPUT_GAMEPAD_START);
    CHECK(gamePad.mode==PAD_PAUSED && !BUTTON(PAUSE_ACTION) && !RAW(0x1c));
    press(XINPUT_GAMEPAD_DPAD_DOWN);
    CHECK(DIR(1)==0x43 && !BUTTON(10));
    // Confirm the highlighted pause item, regardless of cursor location.
    press(XINPUT_GAMEPAD_A);
    CHECK(BOUND(10)==OWN && BUTTON(10)==3 && !DIR(1) && !BUTTON(9));
    CHECK(!gamePad.click && !MOUSE && !RAW(0x1c) && !BUTTON(PAUSE_ACTION));
    BUTTON(10)&=~2;
    press(XINPUT_GAMEPAD_A);
    CHECK(BUTTON(10)==1 && !MOUSE);
    press(0);
    CHECK(!BUTTON(10)); // Native buttons activate on release.
    NATIVE(10)=1;
    press(0);
    CHECK(BUTTON(10)==3);
    NATIVE(10)=0;
    press(XINPUT_GAMEPAD_B);
    CHECK(!BUTTON(10) && BUTTON(11)==3 && !RAW(1));
    press(XINPUT_GAMEPAD_START);
    CHECK(BUTTON(PAUSE_ACTION)==3 && !RAW(0x1c) && !MOUSE);
    PAUSE=0;
    press(XINPUT_GAMEPAD_START);
    CHECK(!BUTTON(PAUSE_ACTION) && BOUND(0)==OWN);
    press(0);
    SCREEN=0x51;
    press(0);
    PX=100; PY=200;
    WORD buttons=XINPUT_GAMEPAD_A|XINPUT_GAMEPAD_B|XINPUT_GAMEPAD_START|XINPUT_GAMEPAD_DPAD_RIGHT;
    frame((XINPUT_GAMEPAD){.sThumbLX=32767,.sThumbLY=32767,.wButtons=buttons});
    CHECK(PX==155 && PY==170 && gamePad.click && !BOUND(0));
    CHECK(MOUSE==0x43 && RAW(1)==0x43 && RAW(0x1c)==0x43 && DIR(3)==0x43);
    MOUSE=DIR(3)=0x41;
    press(buttons);
    CHECK(MOUSE==0x41 && DIR(3)==0x41);
    MOUSE=3; // A physical mouse press now owns this field.
    foreground=2;
    press(buttons);
    CHECK(gamePad.mode==PAD_OFF && !gamePad.click && MOUSE==3 && !RAW(1) && !RAW(0x1c) && !DIR(3));
    MOUSE=0;
    foreground=1;
    PX=3439; PY=0;
    frame((XINPUT_GAMEPAD){.sThumbLX=32767,.sThumbLY=32767});
    CHECK(PX==3439 && PY==0);
    RCX_FIELD(DWORD,RCX_ADDR(0x4a8134,0x497144))=255;
    press(XINPUT_GAMEPAD_A);
    CHECK(!MOUSE);
    RCX_FIELD(DWORD,RCX_ADDR(0x4a8134,0x497144))=1;
    press(0);
}

static void checkPauseConfirm(void){
    // Remapped driving actions cannot steal A from an open pause menu.
    SCREEN=0x41;
    padLoad(&padConfig,"custom");
    padConfig.player=1;
    padConfig.pad[PAD_PAUSE]=11; // A
    press(0);
    press(XINPUT_GAMEPAD_A);
    CHECK(BUTTON(PAUSE_ACTION)==3 && !BUTTON(10));
    PAUSE=1;
    press(XINPUT_GAMEPAD_A);
    CHECK(!BUTTON(PAUSE_ACTION) && !BUTTON(10) && !MOUSE);
    press(0);
    press(XINPUT_GAMEPAD_A);
    CHECK(BUTTON(10)==3 && !BUTTON(PAUSE_ACTION) && !MOUSE);
    press(0);
    CHECK(!BUTTON(10));
    foreground=2;
    press(0);
    foreground=1;
    press(XINPUT_GAMEPAD_A);
    CHECK(!BUTTON(10) && !BUTTON(PAUSE_ACTION));
    press(0);
    press(XINPUT_GAMEPAD_A);
    CHECK(BUTTON(10)==3 && !BUTTON(PAUSE_ACTION));
    PAUSE=0;
    press(XINPUT_GAMEPAD_A);
    CHECK(!BUTTON(10) && !BUTTON(PAUSE_ACTION));
    press(0);
    padLoad(&padConfig,"default");
}

static int replayCalls;
#define REPLAY RCX_FIELD(int,RCX_ADDR(0x61e208,0x607210))
#define FOCUS RCX_FIELD(DWORD,RCX_ADDR(0x689694,0x66f71c))
#define ACTIVE RCX_FIELD(DWORD,RCX_ADDR(0x66dcac,0x653d3c))
#define REWIND_WIDGET RCX_FIELD(DWORD,RCX_ADDR(0x66dcc8,0x653d58))
#define STOP_WIDGET RCX_FIELD(DWORD,RCX_ADDR(0x66dcb8,0x653d48))
#define PAUSE_WIDGET RCX_FIELD(DWORD,RCX_ADDR(0x66dcbc,0x653d4c))
#define PLAY_WIDGET RCX_FIELD(DWORD,RCX_ADDR(0x66dcb4,0x653d44))
#define FAST_WIDGET RCX_FIELD(DWORD,RCX_ADDR(0x66dcc0,0x653d50))
static void __fastcall selectReplay(DWORD widget){
    CHECK(REPLAY==1 && widget!=ACTIVE);
    FOCUS=widget;
}
static void __fastcall activateReplay(DWORD widget,int checked,int notify){
    CHECK(REPLAY==1 && widget && widget!=ACTIVE && checked==1 && notify==1);
    replayCalls++;
    ACTIVE=widget==REWIND_WIDGET?PLAY_WIDGET:widget;
    if(widget==STOP_WIDGET){
        REPLAY=2;
        REWIND_WIDGET=STOP_WIDGET=PAUSE_WIDGET=PLAY_WIDGET=FAST_WIDGET=ACTIVE=0;
    }
}

static void checkReplay(void){
    // End a race with remapped controls and B still held.
    SCREEN=4;
    padLoad(&padConfig,"custom");
    padConfig.player=1;
    padConfig.pad[PAD_UP]=11;
    press(0);
    press(XINPUT_GAMEPAD_B);
    CHECK(gamePad.mode==PAD_RACE && BUTTON(12));
    replayFocus=selectReplay;
    replayCheck=activateReplay;
    REPLAY=1;
    press(XINPUT_GAMEPAD_B);
    CHECK(gamePad.mode==PAD_RACE); // no toolbar
    REWIND_WIDGET=100;STOP_WIDGET=200;PAUSE_WIDGET=300;PLAY_WIDGET=400;FAST_WIDGET=500;
    ACTIVE=PAUSE_WIDGET;FOCUS=PLAY_WIDGET;
    SCREEN=0x41;
    press(XINPUT_GAMEPAD_B);
    CHECK(gamePad.mode==PAD_RACE && !replayCalls);
    SCREEN=4;REPLAY=2;
    press(XINPUT_GAMEPAD_B);
    CHECK(gamePad.mode==PAD_RACE && !replayCalls);
    REPLAY=1;
    press(XINPUT_GAMEPAD_B);
    CHECK(gamePad.mode==PAD_REPLAY && !replayCalls && !BUTTON(12) && !RAW(1));
    frame((XINPUT_GAMEPAD){.bRightTrigger=255,.sThumbLX=-30000,.wButtons=XINPUT_GAMEPAD_X|XINPUT_GAMEPAD_Y});
    CHECK(!gamePad.axes[0] && !gamePad.axes[PEDAL_ACTION] && !BUTTON(9) && !BUTTON(10) && !BUTTON(11));
    press(XINPUT_GAMEPAD_A);
    CHECK(ACTIVE==PLAY_WIDGET && FOCUS==PAUSE_WIDGET && !BUTTON(10) && !MOUSE && !gamePad.click);
    press(XINPUT_GAMEPAD_A);
    CHECK(replayCalls==1);
    press(XINPUT_GAMEPAD_START);
    CHECK(ACTIVE==PAUSE_WIDGET && FOCUS==PLAY_WIDGET && !BUTTON(PAUSE_ACTION) && !RAW(0x1c));
    press(0);
    press(XINPUT_GAMEPAD_START);
    CHECK(ACTIVE==PLAY_WIDGET && FOCUS==PAUSE_WIDGET);
    press(XINPUT_GAMEPAD_RIGHT_SHOULDER);
    CHECK(ACTIVE==FAST_WIDGET && !BUTTON(RCX_ADDR(13,14)));
    press(XINPUT_GAMEPAD_RIGHT_SHOULDER);
    CHECK(ACTIVE==FAST_WIDGET);
    press(0);
    press(XINPUT_GAMEPAD_RIGHT_SHOULDER);
    CHECK(ACTIVE==PLAY_WIDGET);
    press(XINPUT_GAMEPAD_LEFT_SHOULDER);
    CHECK(ACTIVE==PLAY_WIDGET && !BUTTON(RCX_ADDR(14,15)) && replayCalls==6);

    // DirectInput can report the same hat as XInput. Never skip twice
    // and don't take an arrow key away from a physical keyboard.
    DIR(3)=3;
    press(XINPUT_GAMEPAD_DPAD_RIGHT);
    CHECK(FOCUS==FAST_WIDGET && DIR(3)==1);
    press(XINPUT_GAMEPAD_DPAD_RIGHT);
    CHECK(FOCUS==FAST_WIDGET);
    DIR(3)=0;
    press(XINPUT_GAMEPAD_A);
    CHECK(ACTIVE==FAST_WIDGET && FOCUS==PAUSE_WIDGET);
    RAW(0xcb)=1;DIR(2)=3;
    press(XINPUT_GAMEPAD_DPAD_LEFT);
    CHECK(FOCUS==STOP_WIDGET && DIR(2)==3);
    RAW(0xcb)=DIR(2)=0;
    press(0);
    press(XINPUT_GAMEPAD_DPAD_LEFT|XINPUT_GAMEPAD_A);
    CHECK(FOCUS==REWIND_WIDGET && ACTIVE==PLAY_WIDGET && replayCalls==8);
    FOCUS=999; // unrelated overlay
    press(XINPUT_GAMEPAD_B);
    CHECK(replayCalls==8 && REPLAY==1);
    FOCUS=PLAY_WIDGET;
    PAUSE=1;press(0);
    CHECK(gamePad.mode==PAD_PAUSED);
    PAUSE=0;press(0);
    foreground=2;press(XINPUT_GAMEPAD_B);
    foreground=1;press(XINPUT_GAMEPAD_B);
    CHECK(replayCalls==8 && gamePad.mode==PAD_REPLAY);
    connected=0;press(0);
    CHECK(gamePad.mode==PAD_RACE && BOUND(10)==OWN); // custom keyboard remains enabled
    connected=1;ticks+=1100;press(XINPUT_GAMEPAD_B);
    CHECK(replayCalls==8 && BOUND(10)==OWN);
    press(0);
    press(XINPUT_GAMEPAD_B);
    CHECK(replayCalls==9 && REPLAY==2 && !RAW(1));
    SCREEN=0x49;
    press(XINPUT_GAMEPAD_B);
    CHECK(gamePad.mode==PAD_MENU && !RAW(1));
    press(0);press(XINPUT_GAMEPAD_B);
    CHECK(RAW(1)==0x43);
    REPLAY=0;SCREEN=4;
    press(0);press(XINPUT_GAMEPAD_A);
    CHECK(!RAW(1) && gamePad.mode==PAD_RACE && BUTTON(10)==3);
    // A second finish in the same session starts with a new toolbar.
    press(0);
    REPLAY=1;
    REWIND_WIDGET=101;STOP_WIDGET=201;PAUSE_WIDGET=301;PLAY_WIDGET=401;FAST_WIDGET=501;
    ACTIVE=PAUSE_WIDGET;FOCUS=PLAY_WIDGET;
    press(0);
    press(XINPUT_GAMEPAD_LEFT_SHOULDER);
    press(0);
    press(XINPUT_GAMEPAD_LEFT_SHOULDER);
    CHECK(replayCalls==11 && ACTIVE==PLAY_WIDGET);
    FOCUS=STOP_WIDGET;
    press(XINPUT_GAMEPAD_A);
    CHECK(replayCalls==12 && REPLAY==2);
    REPLAY=0;
    press(0);
}

static void checkKeyboard(void){
    SCREEN=0x41;
    padLoad(&padConfig,"custom");
    padConfig.enabled=0;
    RAW(0xc8)=NATIVE(4)=asyncKeys[VK_DOWN]=1;
    press(0);
    CHECK(BOUND(4)==OWN && !BUTTON(4) && !BUTTON(6) && !BOUND(0));
    RAW(0x11)=asyncKeys[VK_SPACE]=1;
    press(0);
    CHECK(BUTTON(4)==3 && BUTTON(9)==3);
    minimized=TRUE;
    press(0);
    CHECK(BOUND(4)==DEVICE(2) && !BUTTON(4) && !BUTTON(9));
    minimized=FALSE;
    RAW(0x11)=asyncKeys[VK_SPACE]=0;
    press(0);
    CHECK(BOUND(4)==OWN && !BUTTON(4));
    asyncKeys['P']=1;
    press(0);
    CHECK(BUTTON(PAUSE_ACTION)==3);
    PAUSE=1;
    press(0);
    CHECK(!(BUTTON(PAUSE_ACTION)&2));
    asyncKeys['P']=0;
    press(0);
    asyncKeys['P']=1;
    press(0);
    CHECK(BUTTON(PAUSE_ACTION)==3);
    PAUSE=0;
    press(0);
    CHECK(!(BUTTON(PAUSE_ACTION)&2));
    asyncKeys['P']=0;
    padConfig.custom=0;
    press(0);
    CHECK(BOUND(4)==DEVICE(2) && NATIVE(4)==1);
}

static XINPUT_VIBRATION feedback[4];
static int motorWrites;
static DWORD WINAPI writeSlot(DWORD index,XINPUT_VIBRATION *value){
    CHECK(index<4);
    motorWrites++;
    feedback[index]=*value;
    return (connected&(1u<<index))?ERROR_SUCCESS:ERROR_DEVICE_NOT_CONNECTED;
}
static BOOL buzzing(int index){
    return feedback[index].wLeftMotorSpeed && feedback[index].wRightMotorSpeed;
}
static BOOL quiet(int index){
    return !feedback[index].wLeftMotorSpeed && !feedback[index].wRightMotorSpeed;
}
static void checkRumble(void){
    enum { BODY=0x323000,WHEEL=BODY+0x144+3*0x11c,CAR=0x320000,SPEC=0x325000 };
    VehicleState car;
    CHECK(!vehicleRead(&car) && !car.rpm);
    RCX_FIELD(DWORD,RCX_ADDR(0x61e170,0x607180))=0x310000;
    RCX_FIELD(DWORD,0x310004)=0x311000; // AI first, followed by our local car
    RCX_FIELD(DWORD,0x311000)=0x312000;
    RCX_FIELD(DWORD,0x312004)=CAR;
    RCX_FIELD(BYTE,CAR+0x6c)=6;
    RCX_FIELD(DWORD,CAR+0x20)=BODY;
    RCX_FIELD(DWORD,BODY+0x630)=SPEC;
    RCX_FIELD(BYTE,SPEC+0x1c)=0x10;
    RCX_FIELD(DWORD,SPEC+0x18)=4;
    RCX_FIELD(float,SPEC+0x298)=7200;
    RCX_FIELD(float,SPEC+0x29c)=1500;
    RCX_FIELD(float,BODY+0x5bc)=.75f;
    RCX_FIELD(float,BODY+0x5d0)=6.283185307f;
    RCX_FIELD(int,BODY+0x5d8)=4;
    RCX_FIELD(float,BODY+0x5e4)=.25f;
    RCX_FIELD(float,BODY+0xac)=.25f;
    RCX_FIELD(float,BODY+0xd0)=-1;
    RCX_FIELD(float,WHEEL+0x58)=.3f;
    CHECK(vehicleRead(&car) && car.speed==25 && !car.slip && car.gear==4);
    CHECK(car.bank==4 && fabsf(car.soundRpm-5100.f)<.1f);
    CHECK(fabsf(car.rpm-6000)<.1f && car.turbo && car.throttle==.75f);

    SCREEN=4;
    connected=1;
    padLoad(&padConfig,"default");
    padSetState=writeSlot;
    frame((XINPUT_GAMEPAD){.bRightTrigger=255,.sThumbLX=32767});
    CHECK(!motorWrites); // steering input alone never causes vibration
    RCX_FIELD(float,BODY+0xa4)=.16f;
    CHECK(vehicleRead(&car) && car.slip==1);
    failTimer=TRUE;press(0);CHECK(!motorWrites && !motorTimer);
    failTimer=FALSE;press(0);
    CHECK(buzzing(0) && motorTimer);
    WORD first=feedback[0].wLeftMotorSpeed;
    press(0);
    CHECK(feedback[0].wLeftMotorSpeed>first);
    RCX_FIELD(float,BODY+0xa4)=0;
    RCX_FIELD(float,WHEEL+0x8c)=.18f;
    CHECK(vehicleRead(&car) && car.slip>.3f && car.slip<.7f);
    RCX_FIELD(float,WHEEL+0x8c)=0;
    RCX_FIELD(float,WHEEL+0x3c)=1;
    RCX_FIELD(float,WHEEL+0x40)=.3f;
    CHECK(vehicleRead(&car) && car.slip==1);
    RCX_FIELD(float,WHEEL+0x58)=0;
    CHECK(vehicleRead(&car) && !car.slip); // spinning mid-air
    RCX_FIELD(float,WHEEL+0x58)=.3f;
    RCX_FIELD(float,WHEEL+0x88)=1;
    for(int i=0;i<20;i++)press(0);
    CHECK(quiet(0));
    RCX_FIELD(float,BODY+0x5e4)=.11f;
    press(0);
    CHECK(feedback[0].wLeftMotorSpeed>45000 && feedback[0].wRightMotorSpeed<16000);

    PAUSE=1;press(0);CHECK(quiet(0) && !motorTimer);
    RCX_FIELD(float,WHEEL+0x8c)=.3f;
    PAUSE=0;press(0);CHECK(buzzing(0));
    REPLAY=1;REWIND_WIDGET=100;press(0);CHECK(quiet(0));
    REPLAY=REWIND_WIDGET=0;press(0);CHECK(buzzing(0));
    foreground=2;press(0);CHECK(quiet(0));
    foreground=1;press(0);CHECK(buzzing(0));
    SCREEN=1;press(0);CHECK(quiet(0));
    SCREEN=0x41;press(0);CHECK(buzzing(0));
    RCX_FIELD(DWORD,CAR+0x20)=0xffffffff;
    press(0);CHECK(quiet(0));
    RCX_FIELD(DWORD,CAR+0x20)=BODY;
    padConfig.rumble=.25f;press(0);
    CHECK(buzzing(0) && abs(feedback[0].wLeftMotorSpeed*3-first)<3);
    ticks+=240;motorTimeout(NULL,TRUE);
    CHECK(quiet(0));
    press(0);CHECK(buzzing(0));
    connected=3;ticks+=1000;padConfig.player=2;
    press(0);CHECK(quiet(0) && buzzing(1));
    connected=1;press(0);CHECK(quiet(1));
    padConfig.player=1;press(0);CHECK(buzzing(0));
    padConfig.rumble=0;press(0);CHECK(quiet(0));
    padConfig.rumble=1;press(0);CHECK(buzzing(0));
    padRumbleStop();CHECK(quiet(0) && !motorTimer);
    padSetState=NULL;
}

int main(void){
    devices();
    checkSelection();
    checkDriving();
    checkMenus();
    checkPauseConfirm();
    checkReplay();
    checkKeyboard();
    checkRumble();
    puts("PASS: controller selection, driving, remapping, menu, pause, replay, focus, keyboard-only input, vehicle telemetry and vibration");
    return 0;
}
