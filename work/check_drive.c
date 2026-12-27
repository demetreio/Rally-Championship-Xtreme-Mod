// Simulate begin stage -> slide -> pause -> replay -> next stage -> front end.
// No game process, controller or audio output needed.
#include <windows.h>
#include <assert.h>
#include <stdio.h>
static BYTE image[0x690000];
static DWORD ticks;
static BOOL background;
#define RCX_FIELD(t,a) (*(t*)(image+(a)))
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
    motorFreeBank(&d.audio.bank);
    puts("Driving verified through load, slip, pause, replay, focus, stage switch, mute, menu and terrain fallback.");
    return 0;
}
