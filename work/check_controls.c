// From the repo root: zig cc -target x86-windows-gnu -O2 work/check_controls.c -o work/installer_scratch/check_controls.exe
// Run that executable from any directory. No game, INI files or hardware needed.
#include <windows.h>
#include <xinput.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(expr) do { if(!(expr)){fprintf(stderr,"%s failed at line %d\n",#expr,__LINE__);exit(1);} } while(0)

static BYTE image[0x630000],asyncKeys[256];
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
        {"Controller","Keyboard",1},{"Controller","Player",3},{"Controller","Sensitivity",150},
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
#include "renderer/controls.h"

#define DEVICE(i) (0x6118c0+0x280*(i))
#define BOUND(i) RCX_FIELD(DWORD,0x61b8c8+4*(i))
#define OWN ((DWORD)(uintptr_t)&gamePad.device)
#define RAW(i) RCX_FIELD(BYTE,0x200000+(i))
#define MOUSE RCX_FIELD(BYTE,0x210000)
#define NATIVE(i) RCX_FIELD(BYTE,0x220000+(i))
#define DIR(i) RCX_FIELD(BYTE,0x61b8c0+(i))
#define PX RCX_FIELD(int,0x61b930)
#define PY RCX_FIELD(int,0x61b934)
#define SCREEN RCX_FIELD(int,0x61e9dc)
#define PAUSE RCX_FIELD(int,0x6260d4)
#define BUTTON(i) gamePad.buttons[i]

static void devices(void){
    RCX_FIELD(DWORD,0x6118bc)=4;
    RCX_FIELD(DWORD,0x4a8130)=0;
    RCX_FIELD(DWORD,0x4a8134)=1;
    RCX_FIELD(float,0x4b1100)=3440;
    RCX_FIELD(float,0x4b1104)=1440;
    RCX_FIELD(DWORD,0x6118b4)=0x61b8c0;
    RCX_FIELD(DWORD,0x611890)=4;
    for(int i=0;i<4;i++){ // raw keyboard and mouse, mapped keyboard and legacy pad
        DWORD dev=DEVICE(i);
        RCX_FIELD(BYTE,dev)=i<2?1:5;
        RCX_FIELD(BYTE,dev+1)=i==1?2:0;
        RCX_FIELD(WORD,dev+2)=i==0?256:i==1?20:72;
        RCX_FIELD(BYTE,dev+0x28)=i==2?0x13:0x15;
        RCX_FIELD(DWORD,dev+0x258)=i==0?256:i==1?8:18;
        RCX_FIELD(DWORD,dev+0x27c)=0x200000+i*0x10000;
    }
    for(int i=0;i<18;i++)BOUND(i)=DEVICE(2);
    BOUND(0)=DEVICE(3);
    padReady=TRUE;
    padGetState=readSlot;
}

static void checkSelection(void){
    PadList list={0};
    XINPUT_GAMEPAD p;
    PadConfig c;
    padLoad(&c,"default");
    CHECK(c.enabled && !c.custom && !c.player && c.key[PAD_GAS]==VK_UP && c.key[PAD_PAUSE]=='P');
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
    CHECK(c.player==3 && c.custom && c.pad[PAD_DOWN]==13 && c.key[PAD_PAUSE]=='P');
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
    CHECK(gamePad.mode==PAD_RACE && BOUND(0)==OWN && BOUND(16)==OWN && BOUND(3)==OWN && BOUND(5)==OWN);
    CHECK(gamePad.axes[0]==0x80002000 && gamePad.axes[16]==0x80002000);
    // A slow ramp must produce a large enough first delta for the game.
    frame((XINPUT_GAMEPAD){.sThumbLX=5500,.bRightTrigger=18});
    CHECK(gamePad.axes[0]==0x80002000 && gamePad.axes[16]==0x80002000);
    frame((XINPUT_GAMEPAD){.sThumbLX=5530,.bRightTrigger=19});
    CHECK(gamePad.axes[0]>0x800020a4 && gamePad.axes[16]<0x80001f5c);
    XINPUT_GAMEPAD half={.sThumbLX=16384,.bRightTrigger=128};
    NATIVE(1)=NATIVE(4)=1;
    frame(half);
    CHECK(gamePad.axes[0]==0x80002000 && gamePad.axes[16]==0x80002000);
    NATIVE(1)=NATIVE(4)=0;
    frame(half);
    CHECK(gamePad.axes[0]>0x80002d00 && gamePad.axes[0]<0x80002e00);
    CHECK(gamePad.axes[16]>0x80001000 && gamePad.axes[16]<0x80001100);
    frame((XINPUT_GAMEPAD){.sThumbLX=-32768,.bRightTrigger=255});
    CHECK(gamePad.axes[0]==0x80000000 && gamePad.axes[16]==0x80000000);
    frame((XINPUT_GAMEPAD){.sThumbLX=32767,.bLeftTrigger=255});
    CHECK(gamePad.axes[0]==0x80004000 && gamePad.axes[16]==0x80004000);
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
    CHECK(gamePad.axes[0]==0x80004000 && gamePad.axes[16]==0x80002000 && BUTTON(9)==3);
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
    CHECK(BUTTON(15)==3);
    PAUSE=1;
    press(XINPUT_GAMEPAD_START);
    CHECK(gamePad.mode==PAD_PAUSED && !BUTTON(15) && !RAW(0x1c));
    press(XINPUT_GAMEPAD_A|XINPUT_GAMEPAD_B);
    CHECK(gamePad.click && MOUSE==0x43 && BUTTON(11)==3 && !RAW(1));
    press(XINPUT_GAMEPAD_START);
    CHECK(BUTTON(15)==3 && !RAW(0x1c) && !MOUSE);
    PAUSE=0;
    press(XINPUT_GAMEPAD_START);
    CHECK(!BUTTON(15) && BOUND(0)==OWN);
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
    RCX_FIELD(DWORD,0x4a8134)=255;
    press(XINPUT_GAMEPAD_A);
    CHECK(!MOUSE);
    RCX_FIELD(DWORD,0x4a8134)=1;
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
    CHECK(BUTTON(15)==3);
    PAUSE=1;
    press(0);
    CHECK(!(BUTTON(15)&2));
    asyncKeys['P']=0;
    press(0);
    asyncKeys['P']=1;
    press(0);
    CHECK(BUTTON(15)==3);
    PAUSE=0;
    press(0);
    CHECK(!(BUTTON(15)&2));
    asyncKeys['P']=0;
    padConfig.custom=0;
    press(0);
    CHECK(BOUND(4)==DEVICE(2) && NATIVE(4)==1);
}

int main(void){
    devices();
    checkSelection();
    checkDriving();
    checkMenus();
    checkKeyboard();
    puts("PASS: controller selection, driving, remapping, menu, pause, focus and keyboard-only input");
    return 0;
}
