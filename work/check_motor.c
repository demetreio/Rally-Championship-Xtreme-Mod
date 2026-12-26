// Run from the game Data folder to audition a bank: check_motor.exe [output.wav] [bank number]
// Pass --banks from Data to verify all 15 installed sets without writing any output.
// Run without arguments for the hardware-free queue and gating checks.
#include <assert.h>
#include <stdio.h>
#include "renderer/motor.h"

static double energy(const short *a){
    double e=0;
    for(int i=0;i<MOTOR_FRAMES;i++){
        assert(abs((int)a[i])<30000);
        e+=(double)a[i]*a[i];
    }
    return e/MOTOR_FRAMES;
}

static void preview(FILE *f,unsigned bank){
    MotorBank b={0};motorSelect(&b,bank);
    assert(b.low.pcm && b.mid.pcm && b.overrun.pcm && b.valve[0].pcm && b.valve[1].pcm && b.valve[2].pcm);
    enum { BLOCKS=530 };
    const DWORD bytes=BLOCKS*MOTOR_FRAMES*2;
    const DWORD header[]={0x46464952,bytes+36,0x45564157,0x20746d66,16,
                          0x10001,MOTOR_RATE,MOTOR_RATE*2,0x100002,0x61746164,bytes};
    if(f)assert(fwrite(header,sizeof(header),1,f)==1);
    // Filling the turbo must not add a steady whistle, and a light lift
    // or a downshift on an open throttle must not vent it.
    Motor boost={0};
    VehicleState test={.gear=3,.rpm=5300,.throttle=1,.turbo=TRUE};
    short block[MOTOR_FRAMES];
    for(int i=0;i<175;i++){
        if(i==100)test.throttle=.86f;
        if(i==115)test.gear=2;
        motorMix(&boost,&b,&test,1,0,1,FALSE,block);
        assert(!energy(block) && !boost.vents);
    }
    test.throttle=0;
    motorMix(&boost,&b,&test,1,0,1,FALSE,block);
    assert(energy(block)>1000 && boost.vents==1);
    for(int i=0;i<85;i++)motorMix(&boost,&b,&test,1,0,1,FALSE,block);
    assert(!energy(block) && boost.vents==1);
    test.rpm=2000;test.throttle=1;
    for(int i=0;i<100;i++)motorMix(&boost,&b,&test,1,0,1,FALSE,block);
    test.throttle=0;
    motorMix(&boost,&b,&test,1,0,1,FALSE,block);
    assert(!energy(block) && boost.vents==1);
    Motor full={0},plain={0},muted={0};
    VehicleState car={.gear=1,.turbo=bank!=2,.bank=bank};
    double idle=0,load=0,vent=0,tail=0;
    for(int i=0;i<BLOCKS;i++){
        car.throttle=(i>=34 && i<318) || (i>=394 && i<473)?1:0;
        car.rpm=i<34?1100:i<146?1100+51*(i-34):i<235?4400+27*(i-146):
                i<318?4800+24*(i-235):i<394?6750-47*(i-318):
                i<473?3250+43*(i-394):6600-56*(i-473);
        car.gear=i<146?1:i<235?2:3;
        short pcm[MOTOR_FRAMES],na[MOTOR_FRAMES],silent[MOTOR_FRAMES];
        motorMix(&full,&b,&car,.78f,.76f,.85f,FALSE,pcm);
        motorMix(&muted,&b,&car,0,1,1,FALSE,silent);
        assert(!energy(silent));
        VehicleState other=car;other.turbo=FALSE;
        motorMix(&plain,&b,&other,1,0,1,FALSE,na);
        assert(!energy(na) && !plain.boost && !plain.release);
        double e=energy(pcm);
        if(i<30)idle+=e/30;
        if(i>=110 && i<140)load+=e/30;
        if(i>=318 && i<328)vent+=e/10;
        if(i>=380 && i<390)tail+=e/10;
        if(i==145)assert((!car.turbo || full.boost>.8f) && !full.release);
        if(i==146 || i==318)assert((car.turbo?full.release>.4f:!full.release) && full.burble>.1f);
        if(i==210 || i==390)assert(!full.release && !full.burble);
        if(f)assert(fwrite(pcm,sizeof(pcm),1,f)==1);
    }
    printf("RMS idle %.1f, load %.1f, lift %.1f, coast %.1f\n",
           sqrt(idle),sqrt(load),sqrt(vent),sqrt(tail));
    assert(idle==0 && load>10000 && vent>10000 && tail<1);
    motorFreeBank(&b);
}

static int writes,resets;
static MMRESULT WINAPI queue(HWAVEOUT h,WAVEHDR *b,UINT cb){
    assert(cb==sizeof(*b) && !(b->dwFlags&WHDR_INQUEUE));
    b->dwFlags|=WHDR_INQUEUE;writes++;
    return MMSYSERR_NOERROR;
}
static MMRESULT WINAPI stop(HWAVEOUT h){resets++;return MMSYSERR_NOERROR;}
static void testQueue(void){
    VehicleState car={.rpm=4400,.gear=2,.throttle=1,.turbo=TRUE};
    MotorAudio a={.device=(HWAVEOUT)1,.write=queue,.reset=stop,.exhaust=.76f,.turbo=.85f};
    motorFrame(&a,&car,.5f,FALSE);
    motorFrame(&a,&car,.5f,FALSE);
    assert(a.playing && writes==MOTOR_QUEUE);
    a.blocks[0].dwFlags=WHDR_DONE;
    motorFrame(&a,&car,.5f,TRUE);
    assert(a.next==1 && writes==MOTOR_QUEUE+1);
    motorFrame(&a,NULL,0,FALSE);
    motorFrame(&a,NULL,0,FALSE);
    assert(!a.playing && !a.next && !a.mix.boost && resets==1);
    a.device=NULL;a.exhaust=a.turbo=0;
    motorFrame(&a,&car,1,FALSE);
    assert(!a.playing && !a.device && !a.library);
    motorDrop(&a);
    assert(!a.bank.loaded && !a.bank.overrun.pcm);
}

int main(int argc,char **argv){
    if(argc==2 && !strcmp(argv[1],"--banks")){
        for(unsigned id=1;id<sizeof(motorNames)/sizeof(*motorNames);id++){
            printf("%s ",motorNames[id]);preview(NULL,id);
        }
        argc=1;
    }
    FILE *f=argc>1?fopen(argv[1],"wb"):NULL;
    if(argc>1)assert(f);
    if(argc>1)preview(f,argc>2?(unsigned)atoi(argv[2]):1);
    if(f)assert(!fclose(f));
    testQueue();
    // No new audio when the matching recordings are unavailable.
    Motor m={0};
    MotorBank empty={0};
    for(int j=0;j<3200;j++){
        VehicleState v={.gear=j%9,.rpm=(float)(rand()%24000),.throttle=(rand()%100)*.01f,.turbo=TRUE};
        short pcm[MOTOR_FRAMES];
        motorMix(&m,&empty,&v,1,1,1,j%2,pcm);
        assert(isfinite(m.dc) && isfinite(m.muffled));
        assert(!energy(pcm));
    }
    puts("Silent fallback, queue and reset checks passed.");
    return 0;
}
