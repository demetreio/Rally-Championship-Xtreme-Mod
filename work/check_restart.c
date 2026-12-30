// zig cc -target x86-windows-gnu -O2 work/check_restart.c -o work/installer_scratch/check_restart.exe
// Exercise both launcher layouts without a game, display or input device.
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(expr) do{if(!(expr)){fprintf(stderr,"%s failed at %d\n",#expr,__LINE__);exit(1);}}while(0)
static BYTE image[0x690000];
static int classic;
#ifndef RCX_TEST_CLASSIC
#define RCX_TEST_CLASSIC classic
#endif
#define RCX_FIELD(t,a) (*(t*)(image+(a)))
#define trace(...) ((void)0)
#include "renderer/restart.h"

#define SCREEN RCX_FIELD(int,RCX_ADDR(0x61e9dc,0x607a0c))
#define PAUSED RCX_FIELD(int,RCX_ADDR(0x6260d4,0x60c1d0))
#define MODE RCX_FIELD(int,RCX_ADDR(0x68ce4c,0x672d2c))
#define PLAYERS RCX_FIELD(int,RCX_ADDR(0x68ce78,0x672d58))
#define FREE_SLOTS RCX_FIELD(int,RCX_ADDR(0x4c4404,0x4b39f8))
#define LISTENERS RCX_FIELD(unsigned,RCX_ADDR(0x664480,0x64a51c))
#define LISTENER(i) RCX_FIELD(DWORD,RCX_ADDR(0x664460,0x64a4f8)+4*(i))
#define HISTORY(i) RCX_FIELD(DWORD,RCX_ADDR(0x61e558,0x607588)+4*(i))
#define WIDGET(i) (0x10000u+256*(i))
#define ABORT_Y RCX_FIELD(int,WIDGET(7)+0x30)
static unsigned created,prompts;
static PauseCallback click;

static void __fastcall addListener(PauseCallback fn){
    CHECK(!click && LISTENERS<8);
    click=fn;
    LISTENER(LISTENERS)=(DWORD)fn;
    LISTENERS++;
}
static DWORD __fastcall create(DWORD parent,int x,int y,int width,DWORD style,int flags,const char *label){
    CHECK(click && !width && FREE_SLOTS>0);
    FREE_SLOTS--;
    if(++created==1){
        CHECK(parent==WIDGET(5) && x==0 && y==24 && style==51 && flags==0x40 && !label);
        return WIDGET(15);
    }
    CHECK(created==2 && parent==WIDGET(15) && x==1 && y==1 && style==61 && flags==0x10);
    CHECK(label && !strcmp(label,"Restart"));
    return WIDGET(16);
}
static void __fastcall confirm(int id){
    CHECK(id==0x3cb && !prompts && FREE_SLOTS>=4);
    prompts++;
    for(int i=11;i<=14;i++)RACE_WIDGET(i)=WIDGET(i);
}
static void panel(void){
    memset(&RACE_WIDGET(0),0,32*sizeof(DWORD));
    RACE_WIDGET(0)=WIDGET(0);
    for(int i=5;i<=10;i++)RACE_WIDGET(i)=WIDGET(i);
    RCX_FIELD(DWORD,WIDGET(5)+0x4c)=51;
    RCX_FIELD(DWORD,WIDGET(6)+0x4c)=61;
    RCX_FIELD(DWORD,WIDGET(7)+8)=WIDGET(5);
    ABORT_Y=24;
    PAUSE_CHOICE=PAUSE_RESULT=created=prompts=0;
    PAUSE_DIALOG=1;
    FREE_SLOTS=6;
}
static void setup(void){
    memset(image,0,sizeof(image));
    restart=(Restart){create,confirm,addListener,FALSE};
    click=NULL;
    SCREEN=4;MODE=0x57;PAUSED=PLAYERS=1;
    PAUSE_NEXT=-1;PAUSE_DEPTH=2;
    HISTORY(0)=0x42;HISTORY(1)=0x57;
    LISTENERS=1;LISTENER(0)=RCX_ADDR(0x47eb70,0x47e4f0);
    panel();
}
static void chooseRestart(void){
    restartPoll();restartPoll();
    CHECK(created==2 && ABORT_Y==48 && RACE_WIDGET(15)==WIDGET(15) && RACE_WIDGET(16)==WIDGET(16));
    click(0,1);click(WIDGET(16),0);click(WIDGET(7),1);
    CHECK(!PAUSE_CHOICE);
    click(WIDGET(16),1);click(WIDGET(16),1);
    restartPoll();
    CHECK(PAUSE_CHOICE==PAUSE_RESTART && !PAUSE_DIALOG && !prompts);
    // The game retires the panel between the click and the confirmation.
    memset(&RACE_WIDGET(0),0,32*sizeof(DWORD));
    PAUSE_DIALOG=1;
}
static void prompt(void){
    chooseRestart();
    restartPoll();restartPoll();
    CHECK(prompts==1 && !strcmp(RCX_FIELD(const char *,WIDGET(12)+0x50),"Restart race?"));
    CHECK(!restart.clean && PAUSE_NEXT==-1);
}
static void checkGuards(void){
    setup();
    for(int mode=0;mode<256;mode++){
        MODE=mode;
        CHECK(restartAllowed()==(mode==0x57 || mode==0x58 || mode==0x18 || mode==0x19 || mode==0x29));
    }
#define BLOCKED(change) do{setup();change;int before=ABORT_Y;restartPoll();CHECK(!click && !created && ABORT_Y==before);}while(0)
    BLOCKED(restart.create=NULL);
    BLOCKED(SCREEN=0x41);BLOCKED(PAUSED=0);BLOCKED(PLAYERS=2);BLOCKED(MODE=0);
    BLOCKED(PAUSE_NEXT=1);BLOCKED(PAUSE_DEPTH=255);BLOCKED(PAUSE_CHOICE=2);BLOCKED(PAUSE_RESULT=1);
    BLOCKED(FREE_SLOTS=5);BLOCKED(LISTENERS=8);BLOCKED(LISTENERS=9);BLOCKED(LISTENER(0)=0);
    BLOCKED(RACE_WIDGET(11)=WIDGET(11));BLOCKED(RACE_WIDGET(16)=WIDGET(16));
    BLOCKED(RCX_FIELD(DWORD,WIDGET(7)+8)=0);BLOCKED(ABORT_Y=48);
    BLOCKED(RCX_FIELD(int,RCX_ADDR(0x61e208,0x607210))=1;RCX_FIELD(DWORD,RCX_ADDR(0x66dcc8,0x653d58))=1);
#undef BLOCKED
    setup();chooseRestart();FREE_SLOTS=3;restartPoll();
    CHECK(!prompts && !PAUSE_CHOICE && PAUSE_RESULT==PAUSE_RESUME && !restart.clean);
    setup();prompt();PAUSE_NEXT=9;PAUSE_RESULT=PAUSE_RESTART;click(WIDGET(13),1);
    CHECK(PAUSE_RESULT==PAUSE_RESUME && PAUSE_NEXT==9 && PAUSE_DEPTH==2 && !restart.clean);
}
static void checkRace(void){
    setup();LISTENERS=7;
    prompt();
    // The native listener sets Resume for No and passes the pending choice for Yes.
    PAUSE_RESULT=PAUSE_RESUME;click(WIDGET(14),1);
    CHECK(PAUSE_NEXT==-1 && PAUSE_DEPTH==2 && !restart.clean);
    panel();prompt();
    CHECK(LISTENERS==8);
    PAUSE_RESULT=PAUSE_CHOICE;
    click(WIDGET(13),0);CHECK(PAUSE_NEXT==-1);
    click(WIDGET(13),1);click(WIDGET(13),1);restartPoll();
    CHECK(PAUSE_RESULT==PAUSE_RESUME && PAUSE_NEXT==1 && restart.clean);
    CHECK(PAUSE_DEPTH==3 && HISTORY(2)==RACE_SCREEN && HISTORY(0)==0x42 && HISTORY(1)==0x57);
}
// With -DRCX_TEST_CLASSIC=0 or 1, optionally pass matching launcher paths.
// Both editions' .text sections have identical file and image offsets.
static void checkLauncher(const char *file){
    FILE *f=fopen(file,"rb");
    CHECK(f && fread(image,1,0x83000,f)==0x83000);
    fclose(f);
    restartInit(image);
    CHECK(restart.create && restart.confirm && restart.listen);
    image[RCX_ADDR(0x47ed8,0x46d58)]^=1;
    restartInit(image);
    CHECK(!restart.create && !restart.confirm && !restart.listen);
    printf("Matched launcher and rejected changed stack operation: %s\n",file);
}
int main(int argc,char **argv){
    for(classic=0;classic<2;classic++){
        if(classic!=rcxClassic())continue;
        for(int i=1;i<argc;i++)checkLauncher(argv[i]);
        checkGuards();checkRace();
        printf("%s restart checks passed\n",classic?"Original CD":"Updated");
    }
    return 0;
}
