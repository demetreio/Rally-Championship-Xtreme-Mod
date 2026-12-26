// Input adapter for the supported 32-bit Rally layout. The launcher requests
// one update after each native DirectInput poll, before the simulation step.
// All actions go to the game. No system events, hooks or background polling.
#ifndef RCX_CONTROLS_H
#define RCX_CONTROLS_H
#include "pad_menu.h"
#include "pad_replay.h"
#include "rumble.h"
#include <stddef.h>

enum { PAD_LEFT,PAD_RIGHT,PAD_GAS,PAD_BRAKE,PAD_HANDBRAKE,PAD_UP,PAD_DOWN,
       PAD_REVERSE,PAD_NEXT,PAD_PREVIOUS,PAD_PAUSE,PAD_WHEEL,PAD_COUNT };
static const struct { const char *name; BYTE action,pad,key; } bindings[PAD_COUNT]={
    {"Left",1,17,VK_LEFT},{"Right",2,18,VK_RIGHT},
    {"Accelerate",4,16,VK_UP},{"Brake",6,15,VK_DOWN},
    {"Handbrake",9,11,VK_SPACE},{"ShiftUp",10,14,'A'},{"ShiftDown",11,13,'Z'},
    {"Reverse",12,12,VK_LCONTROL},{"CameraNext",13,10,'2'},{"CameraPrev",14,9,'1'},
    {"Pause",15,5,'P'},{"WheelChange",17,6,VK_RETURN}
};
typedef struct {
    int enabled,custom,player;
    float dead,trigger,sensitivity,rumble;
    BYTE pad[PAD_COUNT],key[PAD_COUNT];
} PadConfig;

static int padSetting(const char *file,const char *group,const char *name,int def,int lo,int hi){
    int n=(int)GetPrivateProfileIntA(group,name,def,file);
    return n>=lo && n<=hi?n:def;
}
static void padLoad(PadConfig *c,const char *file){
    c->enabled=padSetting(file,"Controller","Enabled",1,0,1);
    c->custom=padSetting(file,"Controller","Keyboard",0,0,1);
    c->player=padSetting(file,"Controller","Player",0,0,4);
    c->dead=padSetting(file,"Controller","Deadzone",15,0,50)*.01f;
    c->trigger=padSetting(file,"Controller","Trigger",5,0,50)*.01f;
    c->rumble=padSetting(file,"Controller","Rumble",75,0,100)*.01f;
    c->sensitivity=padSetting(file,"Controller","Sensitivity",100,50,150)*.01f;
    for(int i=0;i<PAD_COUNT;i++){
        c->pad[i]=(BYTE)padSetting(file,"Pad",bindings[i].name,bindings[i].pad,0,24);
        c->key[i]=(BYTE)padSetting(file,"Keys",bindings[i].name,bindings[i].key,0,254);
    }
}
static float padRange(float x,float cut){
    return x<=cut?0:x>=1?1:(x-cut)/(1-cut);
}
static void padValues(const PadConfig *c,const XINPUT_GAMEPAD *p,float value[25]){
    value[0]=0;
    for(int i=1;i<=14;i++)
        value[i]=!!(p->wButtons&(1u<<(i<=10?i-1:i+1)));
    value[15]=padRange(p->bLeftTrigger/255.f,c->trigger);
    value[16]=padRange(p->bRightTrigger/255.f,c->trigger);
    const int dirs[]={-p->sThumbLX,p->sThumbLX,p->sThumbLY,-p->sThumbLY,
                      -p->sThumbRX,p->sThumbRX,p->sThumbRY,-p->sThumbRY};
    for(int i=0;i<8;i++)value[i+17]=padRange(dirs[i]/32767.f,c->dead);
}

typedef DWORD (WINAPI *PadGetState)(DWORD,XINPUT_STATE*);
typedef struct { DWORD checked[4],packet[4]; BYTE seen,online; int player; } PadList;

// Poll connected controllers each tick. Limit probing empty slots, which
// can be expensive on Bluetooth. A resting pad cannot steal the active one.
static int padRead(PadList *list,PadGetState read,const PadConfig *c,DWORD now,XINPUT_GAMEPAD *out){
    XINPUT_STATE states[4]={0};
    int preferred=c->player-1,current=list->player-1,first=-1;
    *out=(XINPUT_GAMEPAD){0};
    if(!read || !c->enabled)return 0;
    for(int i=0;i<4;i++){
        unsigned bit=1u<<i;
        if(preferred>=0 && preferred!=i)continue;
        if((list->seen&bit) && !(list->online&bit) && now-list->checked[i]<1000)continue;
        list->checked[i]=now;
        list->seen|=bit;
        if(read(i,&states[i])!=ERROR_SUCCESS){
            list->online&=~bit;
            continue;
        }
        if(first<0)first=i;
        if(!(list->online&bit) || list->packet[i]!=states[i].dwPacketNumber){
            float values[25];
            padValues(c,&states[i].Gamepad,values);
            for(int j=1;j<=24;j++)if(values[j]>.04f){current=i;break;}
        }
        list->online|=bit;
        list->packet[i]=states[i].dwPacketNumber;
    }
    if(preferred>=0 || current<0 || !(list->online&(1u<<current)))current=first;
    if(current>=0)*out=states[current].Gamepad;
    return list->player=current+1;
}

// Only the selected action pointers refer to this object. It never enters
// the DirectInput enumeration or force feedback list owned by the game.
typedef struct {
    BYTE header[0x278];
    DWORD *axes;
    BYTE *buttons;
} PadDevice;
_Static_assert(offsetof(PadDevice,buttons)==0x27c,"Build the RCX input adapter for x86");
typedef struct {
    PadDevice device;
    DWORD axes[18],saved[18];
    BYTE buttons[18];
    WORD inhibit;
    int mode;
    BOOL click;
} PadFrame;

static DWORD padDeviceIndex(DWORD device){
    DWORD count=RCX_FIELD(DWORD,0x6118bc);
    DWORD offset=device-0x6118c0;
    if(count>64 || offset>=count*0x280 || offset%0x280 ||
       (RCX_FIELD(BYTE,device)&5)!=5 || RCX_FIELD(WORD,device+2)!=72)return 0;
    return RCX_FIELD(BYTE,device+0x28);
}

static unsigned padKeyboard(const PadConfig *c){
    unsigned keys=0;
    // Keep an existing legacy keyboard layout unless the player opted in.
    if(!c->custom){
        DWORD count=RCX_FIELD(DWORD,0x6118bc);
        for(DWORD j=0;j<count && count<=64;j++){
            DWORD dev=0x6118c0+j*0x280;
            if(padDeviceIndex(dev)!=0x13)continue;
            DWORD data=RCX_FIELD(DWORD,dev+0x27c);
            if(data<0x10000 || data>UINT32_MAX-18)continue;
            for(int i=0;i<PAD_COUNT;i++)
                if(RCX_FIELD(BYTE,data+bindings[i].action)&1)keys|=1u<<i;
            return keys;
        }
    }
    // Read only assigned keys while this game is in the foreground.
    for(int i=0;i<PAD_COUNT;i++){
        UINT key=c->key[i];
        if(!key)continue;
        UINT code=MapVirtualKeyA(key,MAPVK_VK_TO_VSC_EX);
        UINT scan=(code&255)|((code&0xff00)==0xe000?128:0);
        DWORD raw=scan?padMenuRaw(0,scan):0;
        if((raw && (RCX_FIELD(BYTE,raw)&1)) || (GetAsyncKeyState(key)&0x8000))keys|=1u<<i;
    }
    return keys;
}
static DWORD padAxis(float v){
    // RCX needs a change greater than .01 in its normalized axis to
    // switch back from a keyboard. A gentle ramp must also cross it.
    if(v>-.022f && v<.022f)v=0;
    if(v>1)v=1;
    if(v<-1)v=-1;
    return 0x80000000u|(DWORD)(8192.f*(1+v)+.5f);
}
static void padBind(PadFrame *f,int id,BOOL enable){
    DWORD own=(DWORD)(uintptr_t)&f->device;
    DWORD addr=0x61b8c8+4*id;
    DWORD existing=RCX_FIELD(DWORD,addr);
    if(enable){
        if(existing!=own){
            f->saved[id]=existing;
            RCX_FIELD(DWORD,addr)=own;
        }
    }else if(existing==own){
        // A re-enumeration invalidates the old selections. Never restore
        // the duplicate legacy pad state after an XInput disconnect.
        DWORD type=padDeviceIndex(f->saved[id]);
        RCX_FIELD(DWORD,addr)=type && type!=0x15 && type!=0x14?f->saved[id]:0;
        f->saved[id]=0;
    }
}
static void padButton(PadFrame *f,int id,BOOL held){
    if(!held)f->buttons[id]=0;
    else if(!f->buttons[id])f->buttons[id]=3; // held + one consumable press
}

enum { PAD_OFF,PAD_MENU,PAD_RACE,PAD_PAUSED,PAD_REPLAY };
static void padStep(PadFrame *f,const PadConfig *c,const XINPUT_GAMEPAD *p,BOOL connected,
                    int mode,unsigned keys,DWORD now){
    BOOL race=mode==PAD_RACE,paused=mode==PAD_PAUSED,replay=mode==PAD_REPLAY;
    BOOL mapped=mode!=PAD_OFF && (connected || (c->custom && (race || paused)));
    f->device.axes=f->axes;
    f->device.buttons=f->buttons;
    f->device.header[0x28]=0x15;
    XINPUT_GAMEPAD pad={0};
    if(connected && mode!=PAD_OFF)pad=*p;
    if(f->mode!=mode){
        if(f->mode!=PAD_OFF || replay || paused)f->inhibit|=pad.wButtons;
        // A held pause binding (including a keyboard key or trigger)
        // must not toggle the new mode again on its first tick.
        BYTE heldPause=f->buttons[15]&1;
        memset(f->buttons,0,sizeof(f->buttons));
        if((race || paused) && (f->mode==PAD_RACE || f->mode==PAD_PAUSED))
            f->buttons[15]=heldPause;
        f->mode=mode;
    }
    f->inhibit&=pad.wButtons;
    pad.wButtons&=~f->inhibit;
    // Focused pause buttons read mapped action 10 (ShiftUp) or Enter.
    // Reserve A for that press and release, even if bound to Pause while
    // driving. A mouse click would operate the widget under the pointer.
    BOOL confirm=paused && (pad.wButtons&XINPUT_GAMEPAD_A);
    if(confirm)pad.wButtons&=~XINPUT_GAMEPAD_A;
    float v[25];
    padValues(c,&pad,v);
    f->click=padMenu(connected && (mode==PAD_MENU || paused),pad.wButtons,
                     v[18]-v[17],v[19]-v[20],paused,now);

    // Independent keyboard steering and pedal buttons retain RCX's own
    // digital smoothing. Controller axes use the native 14-bit ranges.
    float turn=(v[c->pad[PAD_RIGHT]]-v[c->pad[PAD_LEFT]])*c->sensitivity;
    float pedals=v[c->pad[PAD_BRAKE]]-v[c->pad[PAD_GAS]];
    // RCX stays in digital mode until it sees axis motion. Re-center
    // while a driving key is held so a steady stick/trigger can retake
    // control immediately upon key release.
    if(keys&((1u<<PAD_LEFT)|(1u<<PAD_RIGHT)))turn=0;
    if(keys&((1u<<PAD_GAS)|(1u<<PAD_BRAKE)))pedals=0;
    f->axes[0]=race?padAxis(turn):0;
    f->axes[16]=race?padAxis(pedals):0;
    for(int i=0;i<PAD_COUNT;i++){
        int id=bindings[i].action;
        BOOL held=(keys&(1u<<i))!=0;
        if(race || (paused && i==PAD_PAUSE)){
            if(i>=PAD_HANDBRAKE && v[c->pad[i]]>=.45f)held=TRUE;
        }else if(paused && i==PAD_UP)held=confirm || (!c->custom && held);
        else if(paused && i==PAD_DOWN)held=!!(pad.wButtons&XINPUT_GAMEPAD_B);
        else if(replay || c->custom || (i!=PAD_UP && i!=PAD_DOWN))held=FALSE;
        padButton(f,id,mapped && held);
        padBind(f,id,mapped && (race || replay || i==PAD_PAUSE || i==PAD_UP || i==PAD_DOWN));
    }
    if(replay && connected){
        // Replay shortcuts are one press per release, independent of
        // remapped driving controls and the frame rate.
        f->inhibit|=pad.wButtons;
        padReplay(p->wButtons,pad.wButtons);
    }
    padBind(f,0,connected && race);
    padBind(f,16,connected && race);
    // Keep any duplicate DirectInput pedal axes from fighting XInput.
    padBind(f,3,connected && race);
    padBind(f,5,connected && race);
}

static PadFrame gamePad;
static PadConfig padConfig;
static PadGetState padGetState;
static PadList padList;
static BOOL padReady;

static void padInit(void){
    if(padReady || (uintptr_t)GetModuleHandleW(NULL)!=0x400000)return;
    const BYTE *exe=(const BYTE*)GetModuleHandleW(NULL);
    const IMAGE_NT_HEADERS *pe=(const IMAGE_NT_HEADERS*)(exe+((const IMAGE_DOS_HEADER*)exe)->e_lfanew);
    if(pe->OptionalHeader.SizeOfImage<0x28ce78 ||
       memcmp(exe+0x110cb,"\xe8\x00\xef\xff\xff\xe8\xac\x4e\x03\x00",10) ||
       memcmp(exe+0x45f81,"\x6a\xff\xff\x15\x44\x12\x4a\x00\xc3",9) ||
       memcmp(exe+0xb7c74,"scottish2",10) || memcmp(exe+0xa6116,"CreateRally8@4",14))return;
    padLoad(&padConfig,".\\RCX-Controls.ini");
    if(padConfig.enabled){
        padReplayInit(exe);
        HMODULE lib=LoadLibraryExW(L"xinput1_4.dll",NULL,LOAD_LIBRARY_SEARCH_SYSTEM32);
        if(!lib)lib=LoadLibraryExW(L"xinput9_1_0.dll",NULL,LOAD_LIBRARY_SEARCH_SYSTEM32);
        if(lib){
            padGetState=(PadGetState)GetProcAddress(lib,"XInputGetState");
            if(padGetState && padConfig.rumble>0)
                padSetState=(PadSetState)GetProcAddress(lib,"XInputSetState");
        }
    }
    padReady=TRUE;
    trace("Controls: XInput %s, player %d (0 auto), keys %s, deadzone %.0f%%, rumble %.0f%%",
          padGetState?"ready":"off",padConfig.player,padConfig.custom?"custom":"native",100*padConfig.dead,padSetState?100*padConfig.rumble:0.f);
}
static void padPoll(void){
    if(!padReady)return;
    DWORD pid=0,now=GetTickCount();
    HWND fg=GetForegroundWindow();
    if(fg)GetWindowThreadProcessId(fg,&pid);
    int screen=RCX_FIELD(int,0x61e9dc);
    BOOL racing=screen==4 || screen==0x41;
    int mode=racing?(RCX_FIELD(int,0x6260d4)?PAD_PAUSED:PAD_RACE):PAD_MENU;
    if(pid!=GetCurrentProcessId() || IsIconic(fg))mode=PAD_OFF;
    XINPUT_GAMEPAD pad={0};
    int player=0;
    if(mode!=PAD_OFF){
        int previous=padList.player;
        player=padRead(&padList,padGetState,&padConfig,now,&pad);
        if(player && screen==4 && mode==PAD_RACE && padReplayActive()){
            mode=PAD_REPLAY;
            if(player!=previous)gamePad.inhibit|=pad.wButtons;
        }
        if(player!=previous)trace("Controls: active Xbox player %d (0 disconnected)",player);
    }
    unsigned keys=mode!=PAD_OFF && mode!=PAD_REPLAY && (player || padConfig.custom)?padKeyboard(&padConfig):0;
    padStep(&gamePad,&padConfig,&pad,player!=0,mode,keys,now);
    padRumble(mode==PAD_RACE?player:0,padConfig.rumble,now);
}
#endif
