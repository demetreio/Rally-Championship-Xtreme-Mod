// The race pause panel is a tree of native widgets. Build one more child
// using the game's styles so mouse, keyboard and mapped pad input all use
// the same focus, hit testing, sounds and confirmation as the other rows.
#ifndef RCX_RESTART_H
#define RCX_RESTART_H
#include "pad_menu.h"

typedef void (__fastcall *PauseCallback)(DWORD button,int checked);
typedef DWORD (__fastcall *PauseCreate)(DWORD parent,int x,int y,int width,DWORD style,int flags,const char *label);
typedef void (__fastcall *PauseConfirm)(int stringId);
typedef void (__fastcall *PauseRegister)(PauseCallback callback);
typedef struct {
    PauseCreate create;
    PauseConfirm confirm;
    PauseRegister listen;
    BOOL clean;
} Restart;
static Restart restart;

// The native cleanup loop releases and clears all 32 slots, including the
// two spare slots after the Yes/No dialog. Slots 1..4 belong to pace notes.
#define RACE_WIDGET(i) RCX_FIELD(DWORD,RCX_ADDR(0x66d6e0,0x653778)+4*(i))
#define PAUSE_DIALOG RCX_FIELD(int,RCX_ADDR(0x66dca0,0x653d30))
#define PAUSE_CHOICE RCX_FIELD(int,RCX_ADDR(0x66dca4,0x653d34))
#define PAUSE_RESULT RCX_FIELD(int,RCX_ADDR(0x66dca8,0x653d38))
#define PAUSE_NEXT RCX_FIELD(int,RCX_ADDR(0x4b9e1c,0x4a9510))
#define PAUSE_DEPTH RCX_FIELD(unsigned,RCX_ADDR(0x61e9c8,0x6079f8))
enum { RACE_SCREEN=4, PAUSE_RESUME=1, PAUSE_RESTART=6 };

static void restartInit(const BYTE *exe){
    // Verify the constructor, button listener table, confirmation dispatch,
    // pause transition, widget pool and screen stack on each launcher.
    restart=(Restart){0};
    const IMAGE_NT_HEADERS *pe=(const IMAGE_NT_HEADERS*)(exe+((const IMAGE_DOS_HEADER*)exe)->e_lfanew);
    if(pe->OptionalHeader.SizeOfImage<RCX_ADDR(0x28ce7c,0x272d5c))return;
    if(memcmp(exe+RCX_ADDR(0x76cb0,0x761a0),"\x55\x56\x57\x8b\xfa\x8b\xe9\xe8",8) ||
       memcmp(exe+RCX_ADDR(0x7ec5d,0x7e5dd),"\x83\xc0\xfe\x83\xf8\x03\x77\x59",8))return;
    if(rcxClassic()){
        if(memcmp(exe+0x7e4b7,"\x83\xc6\x04\x81\xfe\xf8\x37\x65\x00",9) ||
           memcmp(exe+0x76300,"\xa1\x1c\xa5\x64\x00\x89\x0c\x85\xf8\xa4\x64\x00",12) ||
           memcmp(exe+0x7e3e0,"\xa1\xe8\x3b\x65\x00\x56\x6a\x00\x6a\x40",10) ||
           memcmp(exe+0x82740,"\x8b\x15\xf4\x39\x4b\x00",6) ||
           memcmp(exe+0x619ef,"\xc7\x05\x10\x95\x4a\x00\xfe\xff\xff\xff",10) ||
           memcmp(exe+0x46d58,"\x89\x0d\xf8\x79\x60\x00\x8b\x34\x8d\x88\x75\x60\x00",13))return;
    }else if(memcmp(exe+0x7eb37,"\x83\xc6\x04\x81\xfe\x60\xd7\x66\x00",9) ||
             memcmp(exe+0x76e40,"\xa1\x80\x44\x66\x00\x89\x0c\x85\x60\x44\x66\x00",12) ||
             memcmp(exe+0x7ea60,"\xa1\x58\xdb\x66\x00\x56\x6a\x00\x6a\x40",10) ||
             memcmp(exe+0x82db0,"\x8b\x15\x00\x44\x4c\x00",6) ||
             memcmp(exe+0x6281f,"\xc7\x05\x1c\x9e\x4b\x00\xfe\xff\xff\xff",10) ||
             memcmp(exe+0x47ed8,"\x89\x0d\xc8\xe9\x61\x00\x8b\x34\x8d\x58\xe5\x61\x00",13))return;
    restart.create=(PauseCreate)(exe+RCX_ADDR(0x76cb0,0x761a0));
    restart.confirm=(PauseConfirm)(exe+RCX_ADDR(0x7ea60,0x7e3e0));
    restart.listen=(PauseRegister)(exe+RCX_ADDR(0x76e40,0x76300));
}

static BOOL restartAllowed(void){
    // Solo quick play, championship and challenge. Recce shares the pause
    // UI, and demos and network play can all use the same race screen.
    int mode=RCX_FIELD(int,RCX_ADDR(0x68ce4c,0x672d2c));
    return RCX_FIELD(int,RCX_ADDR(0x61e9dc,0x607a0c))==RACE_SCREEN &&
           RCX_FIELD(int,RCX_ADDR(0x6260d4,0x60c1d0)) && PAUSE_NEXT==-1 &&
           RCX_FIELD(int,RCX_ADDR(0x68ce78,0x672d58))==1 &&
           (mode==0x57 || mode==0x58 || mode==0x18 || mode==0x19 || mode==0x29) &&
           !(RCX_FIELD(int,RCX_ADDR(0x61e208,0x607210))==1 && RCX_FIELD(DWORD,RCX_ADDR(0x66dcc8,0x653d58))) &&
           PAUSE_DEPTH<255;
}

static void __fastcall restartClick(DWORD button,int checked){
    if(!checked || !button)return;
    if(button==RACE_WIDGET(16) && !PAUSE_CHOICE && restartAllowed()){
        // The game retires the panel after the event loop. Choice 6 is
        // outside its four built-in prompts, so we supply the new prompt.
        PAUSE_CHOICE=PAUSE_RESTART;
        PAUSE_DIALOG=0;
    }else if(button==RACE_WIDGET(13) && PAUSE_RESULT==PAUSE_RESTART){
        // The native listener runs first. No remains its ordinary Resume.
        PAUSE_RESULT=PAUSE_RESUME;
        if(!restartAllowed())return;
        // Returning screen 4 directly would keep ticking the current race.
        // The Back transition pops one screen and runs leave/enter even
        // for the same ID. Push only our own entry, preserving menu history.
        unsigned depth=PAUSE_DEPTH;
        RCX_FIELD(DWORD,RCX_ADDR(0x61e558,0x607588)+4*depth)=RACE_SCREEN;
        PAUSE_DEPTH=depth+1;
        PAUSE_NEXT=1;
        restart.clean=TRUE;
        trace("Pause: restarting current race");
    }
}

static BOOL restartListen(void){
    unsigned n=RCX_FIELD(unsigned,RCX_ADDR(0x664480,0x64a51c));
    if(n>8)return FALSE;
    BOOL native=FALSE;
    for(unsigned i=0;i<n;i++){
        DWORD fn=RCX_FIELD(DWORD,RCX_ADDR(0x664460,0x64a4f8)+4*i);
        if(fn==RCX_ADDR(0x47eb70,0x47e4f0))native=TRUE;
        if(fn==(DWORD)restartClick)return native;
    }
    if(!native || n==8)return FALSE;
    restart.listen(restartClick);
    return TRUE;
}

static void restartPoll(void){
    if(!restart.create)return;
    int available=RCX_FIELD(int,RCX_ADDR(0x4c4404,0x4b39f8));
    if(PAUSE_CHOICE==PAUSE_RESTART){
        if(PAUSE_DIALOG && !RACE_WIDGET(0) && !RACE_WIDGET(11)){
            if(available<4 || !restartAllowed()){
                PAUSE_CHOICE=0;
                PAUSE_RESULT=PAUSE_RESUME;
                return;
            }
            restart.confirm(0x3cb);
            RCX_FIELD(const char *,RACE_WIDGET(12)+0x50)="Restart race?";
        }
        return;
    }
    if(PAUSE_CHOICE || PAUSE_RESULT || RACE_WIDGET(15) || RACE_WIDGET(16) ||
       !RACE_WIDGET(0) || RACE_WIDGET(11) || available<6 || !restartAllowed())return;
    DWORD parent=RACE_WIDGET(5),label=RACE_WIDGET(6),abortRow=RACE_WIDGET(7);
    if(!parent || !label || !abortRow || RCX_FIELD(DWORD,abortRow+8)!=parent ||
       RCX_FIELD(int,abortRow+0x30)!=24 || !restartListen())return;
    // Abort and its child Quit Game move down together. Both visuals and
    // native hit boxes inherit their positions from this same tree.
    DWORD row=restart.create(parent,0,24,0,RCX_FIELD(DWORD,parent+0x4c),0x40,NULL);
    RACE_WIDGET(15)=row;
    RACE_WIDGET(16)=restart.create(row,1,1,0,RCX_FIELD(DWORD,label+0x4c),0x10,"Restart");
    RCX_FIELD(int,abortRow+0x30)=48;
    trace("Pause: Restart available");
}
#endif
