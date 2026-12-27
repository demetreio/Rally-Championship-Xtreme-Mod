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
    if(rcxClassic()){
        if(!memcmp(exe+0x32c00,"\xa1\x10\x72\x60\x00\xc3",6) &&
           !memcmp(exe+0x7e910,"\xa1\x58\x3d\x65\x00\x85\xc0",7) &&
           !memcmp(exe+0x7eb1e,"\xb9\x90\xe7\x47\x00\xe9\xd8\x77\xff\xff",10) &&
           !memcmp(exe+0x82110,"\x57\x8b\xf9\xe8\xf8\x00\x00\x00\x85\xc0",10) &&
           !memcmp(exe+0x76270,"\x66\x8b\x41\x54\x83\xfa\x01\x75\x08\x84\xc2",11)){
            replayFocus=(ReplayFocus)(exe+0x82110);
            replayCheck=(ReplayCheck)(exe+0x76270);
        }
    }else if(!memcmp(exe+0x343f0,"\xa1\x08\xe2\x61\x00\xc3",6) &&
       !memcmp(exe+0x7ef80,"\xa1\xc8\xdc\x66\x00\x85\xc0",7) &&
       !memcmp(exe+0x7f18e,"\xb9\x10\xee\x47\x00\xe9\xa8\x7c\xff\xff",10) &&
       !memcmp(exe+0x82780,"\x57\x8b\xf9\xe8\x08\x01\x00\x00\x85\xc0",10) &&
       !memcmp(exe+0x76d80,"\x66\x8b\x41\x54\x83\xfa\x01\x75\x1a\xa8\x01",11)){
        replayFocus=(ReplayFocus)(exe+0x82780);
        replayCheck=(ReplayCheck)(exe+0x76d80);
    }
}

static BOOL padReplayActive(void){
    return replayFocus && replayCheck && RCX_FIELD(int,RCX_ADDR(0x61e208,0x607210))==1 &&
           RCX_FIELD(DWORD,RCX_ADDR(0x66dcc8,0x653d58))!=0;
}

static void padReplay(WORD held,WORD edge){
    // DirectInput also publishes the controller hat as arrow presses.
    // Consume only duplicate edges, leaving real keyboard arrows alone.
    DWORD directions=(held&15)?padDirections():0;
    if(directions){
        static const BYTE arrows[]={0xc8,0xd0,0xcb,0xcd};
        for(int i=0;i<4;i++)if(held&(1u<<i)){
            DWORD key=padMenuRaw(0,arrows[i]);
            if(!key || !(RCX_FIELD(BYTE,key)&1))RCX_FIELD(BYTE,directions+i)&=~2;
        }
    }
    if(!edge)return;

    // Focus is the pulsing selection. The red button is the current
    // playback mode and RCX disables it until the mode changes.
    enum { RESTART,STOP,PAUSE,PLAY,FAST,COUNT };
    const DWORD button[COUNT]={
        RCX_FIELD(DWORD,RCX_ADDR(0x66dcc8,0x653d58)),RCX_FIELD(DWORD,RCX_ADDR(0x66dcb8,0x653d48)),
        RCX_FIELD(DWORD,RCX_ADDR(0x66dcbc,0x653d4c)),RCX_FIELD(DWORD,RCX_ADDR(0x66dcb4,0x653d44)),
        RCX_FIELD(DWORD,RCX_ADDR(0x66dcc0,0x653d50))
    };
    DWORD focusAddr=RCX_ADDR(0x689694,0x66f71c),activeAddr=RCX_ADDR(0x66dcac,0x653d3c);
    DWORD focus=RCX_FIELD(DWORD,focusAddr),active=RCX_FIELD(DWORD,activeAddr);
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
    if(RCX_FIELD(DWORD,focusAddr)==RCX_FIELD(DWORD,activeAddr))
        replayFocus(button[target==PAUSE?PLAY:PAUSE]);
}
#endif
