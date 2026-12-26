// The post-finish toolbar shares screen 4 with driving. The replay phase
// runs from the creation of its five buttons to the Stop callback.
#ifndef RCX_PAD_REPLAY_H
#define RCX_PAD_REPLAY_H
#include "pad_menu.h"

typedef void (__fastcall *ReplayFocus)(DWORD widget);
typedef void (__fastcall *ReplayCheck)(DWORD widget,int checked,int notify);
static ReplayFocus replayFocus;
static ReplayCheck replayCheck;

static void padReplayInit(const BYTE *exe){
    // Validate the phase getter, toolbar creation, callback registration
    // and both widget operations on the supported x86 launchers.
    if(!memcmp(exe+0x343f0,"\xa1\x08\xe2\x61\x00\xc3",6) &&
       !memcmp(exe+0x7ef80,"\xa1\xc8\xdc\x66\x00\x85\xc0",7) &&
       !memcmp(exe+0x7f18e,"\xb9\x10\xee\x47\x00\xe9\xa8\x7c\xff\xff",10) &&
       !memcmp(exe+0x82780,"\x57\x8b\xf9\xe8\x08\x01\x00\x00\x85\xc0",10) &&
       !memcmp(exe+0x76d80,"\x66\x8b\x41\x54\x83\xfa\x01\x75\x1a\xa8\x01",11)){
        replayFocus=(ReplayFocus)(exe+0x82780);
        replayCheck=(ReplayCheck)(exe+0x76d80);
    }
}

static BOOL padReplayActive(void){
    return replayFocus && replayCheck && RCX_FIELD(int,0x61e208)==1 &&
           RCX_FIELD(DWORD,0x66dcc8)!=0;
}

static void padReplay(WORD held,WORD edge){
    // DirectInput also publishes the controller hat as arrow presses.
    // Consume only duplicate edges, leaving real keyboard arrows alone.
    if((held&15) && RCX_FIELD(DWORD,0x6118b4)==0x61b8c0 && RCX_FIELD(DWORD,0x611890)==4){
        static const BYTE arrows[]={0xc8,0xd0,0xcb,0xcd};
        for(int i=0;i<4;i++)if(held&(1u<<i)){
            DWORD key=padMenuRaw(0,arrows[i]);
            if(!key || !(RCX_FIELD(BYTE,key)&1))RCX_FIELD(BYTE,0x61b8c0+i)&=~2;
        }
    }
    if(!edge)return;

    // Focus is the pulsing selection. The red button is the current
    // playback mode and RCX disables it until the mode changes.
    enum { RESTART,STOP,PAUSE,PLAY,FAST,COUNT };
    const DWORD button[COUNT]={
        RCX_FIELD(DWORD,0x66dcc8),RCX_FIELD(DWORD,0x66dcb8),RCX_FIELD(DWORD,0x66dcbc),
        RCX_FIELD(DWORD,0x66dcb4),RCX_FIELD(DWORD,0x66dcc0)
    };
    DWORD focus=RCX_FIELD(DWORD,0x689694),active=RCX_FIELD(DWORD,0x66dcac);
    int selected=-1;
    for(int i=0;i<COUNT;i++){
        if(!button[i])return;
        if(button[i]==focus)selected=i;
    }
    if(selected<0 || (active!=button[PLAY] && active!=button[PAUSE] && active!=button[FAST]))return;
    int target=-1;
    if(edge&XINPUT_GAMEPAD_B)target=STOP;
    else if(edge&XINPUT_GAMEPAD_START)target=active==button[PAUSE]?PLAY:PAUSE;
    else if(edge&XINPUT_GAMEPAD_LEFT_SHOULDER)target=RESTART;
    else if(edge&XINPUT_GAMEPAD_RIGHT_SHOULDER)target=active==button[FAST]?PLAY:FAST;
    else{
        int step=!!(edge&XINPUT_GAMEPAD_DPAD_RIGHT)-!!(edge&XINPUT_GAMEPAD_DPAD_LEFT);
        if(step){
            selected=(selected+COUNT+step)%COUNT;
            if(button[selected]==active)selected=(selected+COUNT+step)%COUNT;
            replayFocus(button[selected]);
        }
        if(edge&XINPUT_GAMEPAD_A)target=selected;
    }
    if(target<0 || button[target]==active)return;

    // Notify RCX once through its own button setter. A fake mouse press
    // can hit stale hover state between the GUI's 40 ms updates. Stop
    // destroys the widgets synchronously, so never reuse them afterwards.
    replayCheck(button[target],1,1);
    if(target==STOP || !padReplayActive())return;
    if(RCX_FIELD(DWORD,0x689694)==RCX_FIELD(DWORD,0x66dcac))
        replayFocus(button[target==PAUSE?PLAY:PAUSE]);
}
#endif
