// Simulate begin stage -> slide -> pause -> replay -> next stage -> front end.
// No game process, controller or audio output needed.
#include <windows.h>
#include <assert.h>
#include <stdio.h>
static BYTE image[0x690000];
static DWORD ticks;
static BOOL background;
#define RCX_FIELD(t,a) (*(t*)(image+(uintptr_t)(a)))
#define FIELD(a) RCX_FIELD(int,a)
#define GetTickCount() ticks
#define GetForegroundWindow() ((HWND)1)
#define GetWindowThreadProcessId(hwnd,pid) (*(pid)=1)
#define GetCurrentProcessId() 1
#define IsIconic(hwnd) background
#define RCX_TEST_VEHICLE
static BOOL vehicleLayout(void){return TRUE;}
static BOOL vehicleReadable(DWORD a,DWORD bytes){return a>=0x10000 && a<=sizeof(image)-bytes;}
#include "renderer/rcx.c"
#define FIELD(a) RCX_FIELD(int,a)

static unsigned queued,stopped;
static MMRESULT WINAPI sink(HWAVEOUT h,WAVEHDR *b,UINT length){
    b->dwFlags=WHDR_INQUEUE;
    queued++;return 0;
}
static MMRESULT WINAPI reset(HWAVEOUT h){stopped++;return 0;}
static void frame(Dev *d){
    for(int i=0;i<2;i++)d->audio.blocks[(d->audio.next+i)%MOTOR_QUEUE].dwFlags=WHDR_DONE;
    ticks+=20;driveFrame(d);
}

#ifdef RCX_CONTROLS
static unsigned prompts;
static DWORD __fastcall unexpectedRow(DWORD parent,int x,int y,int width,DWORD style,int flags,const char *label){
    assert(0 && "Restart was already selected");
    return 0;
}
static void __fastcall confirmRestart(int id){
    assert(id==0x3cb);
    prompts++;
    for(int i=11;i<=14;i++)RACE_WIDGET(i)=0x10000+256*i;
}
static void checkRestart(Dev *d){
    // Keep the course fixed so switching stages cannot clear the dirt for us.
    for(int i=0;i<60;i++){d->verge->cz+=.5f;frame(d);}
    float held=d->dirt.metres;
    assert(held>30 && d->dirt.step);
    FIELD(RCX_ADDR(0x61e9dc,0x607a0c))=RACE_SCREEN;
    FIELD(RCX_ADDR(0x6260d4,0x60c1d0))=1;
    FIELD(RCX_ADDR(0x68ce4c,0x672d2c))=0x57;
    FIELD(RCX_ADDR(0x68ce78,0x672d58))=1;
    FIELD(RCX_ADDR(0x4c4404,0x4b39f8))=4;
    restart=(Restart){.create=unexpectedRow,.confirm=confirmRestart};
    PAUSE_NEXT=-1;PAUSE_DIALOG=1;PAUSE_CHOICE=PAUSE_RESTART;

    // A pending prompt belongs to the post-input callback when installed.
    padReady=TRUE;frame(d);
    assert(!prompts && PAUSE_CHOICE==PAUSE_RESTART);
    padReady=FALSE;frame(d);frame(d);
    assert(prompts==1 && !strcmp(RCX_FIELD(const char *,RACE_WIDGET(12)+0x50),"Restart race?"));
    assert(d->dirt.metres==held && !restart.clean);
    PAUSE_RESULT=PAUSE_CHOICE;
    restartClick(RACE_WIDGET(13),1);
    assert(restart.clean && PAUSE_NEXT==1);
    FIELD(RCX_ADDR(0x6260d4,0x60c1d0))=0;
    frame(d);
    assert(!restart.clean && d->dirt.enabled && d->dirt.course==17);
    assert(!d->dirt.step && !d->dirt.metres);
    d->verge->cz+=.5f;frame(d);
    assert(fabsf(d->dirt.metres-.5f)<.01f);
}
#endif

int main(void){
    Dev d={0};
    d.dirt.enabled=TRUE;d.liveCar=TRUE;
    d.pause.paused=&FIELD(RCX_ADDR(0x6260d4,0x60c1d0));
    d.audio=(MotorAudio){.device=(HWAVEOUT)1,.write=sink,.reset=reset,.exhaust=.76f,.turbo=.85f};
    frame(&d);
    assert(!d.dirt.course && !queued);
    FIELD(RCX_ADDR(0x61e9dc,0x607a0c))=4;FIELD(RCX_ADDR(0x68ce70,0x672d50))=2;FIELD(RCX_ADDR(0x68ce74,0x672d54))=1;
    FIELD(RCX_ADDR(0x6824e4,0x668574))=1;RCX_FIELD(float,RCX_ADDR(0x66dcd0,0x653d60))=.7f;
    FIELD(RCX_ADDR(0x61e170,0x607180))=0x310000;FIELD(0x310004)=0x311000;
    FIELD(0x31106c)=6;FIELD(0x311020)=0x320000;
    FIELD(0x320630)=0x330000;FIELD(0x33001c)=16;
    RCX_FIELD(float,0x3205bc)=1;
    RCX_FIELD(float,0x3205d0)=6.283185307f;
    RCX_FIELD(float,0x3205e4)=.25f;
    RCX_FIELD(float,0x3200ac)=.25f;
    RCX_FIELD(float,0x3200d0)=-1;
    RCX_FIELD(float,0x320144+0x58)=.3f;
    for(int i=0;i<=100;i++)frame(&d);
    assert(d.dirt.course==14 && fabsf(d.dirt.metres-50)<.01f);
    assert(d.audio.playing && d.audio.mix.boost>.95f && queued==MOTOR_QUEUE+200);
    RCX_FIELD(float,0x3200a4)=.16f;
    for(int i=0;i<100;i++)frame(&d);
    assert(d.dirt.metres>194 && d.dirt.metres<196);
    float held=d.dirt.metres;
    FIELD(RCX_ADDR(0x6260d4,0x60c1d0))=1;frame(&d);
    assert(!d.audio.playing && stopped==1 && d.dirt.metres==held);
    FIELD(RCX_ADDR(0x6260d4,0x60c1d0))=0;FIELD(RCX_ADDR(0x61e208,0x607210))=1;FIELD(RCX_ADDR(0x66dcc8,0x653d58))=1;
    frame(&d);assert(d.dirt.metres==held && !d.audio.playing);
    FIELD(RCX_ADDR(0x66dcc8,0x653d58))=0;background=TRUE;frame(&d);
    assert(!d.audio.playing && d.dirt.metres==held);
    background=FALSE;FIELD(RCX_ADDR(0x68ce74,0x672d54))=2;frame(&d);
    assert(!d.dirt.step && d.dirt.course==15 && d.audio.playing);
    RCX_FIELD(float,RCX_ADDR(0x66dcd0,0x653d60))=0;frame(&d);
    assert(!d.audio.playing && stopped==2);
    FIELD(RCX_ADDR(0x61e9dc,0x607a0c))=49;frame(&d);
    assert(!d.dirt.course && !d.dirt.metres);
    Verge terrain={.number=17,.painted=TRUE};
    d.liveCar=FALSE;d.verge=&terrain;frame(&d);terrain.cz=.5f;frame(&d);
    assert(d.dirt.course==17 && fabsf(d.dirt.metres-.5f)<.01f && !d.audio.playing);
#ifdef RCX_CONTROLS
    checkRestart(&d);
#endif
    motorFreeBank(&d.audio.bank);
    puts("Driving verified through load, slip, pause, replay, focus, stage switch, mute, menu and terrain fallback.");
    return 0;
}
