// Support the game's own engine recordings with a lower exhaust register
// under load and a short, pressure-dependent valve sound on throttle closure.
#include "telemetry.h"
#include "motor_bank.h"
enum { MOTOR_RATE=44100, MOTOR_FRAMES=441, MOTOR_QUEUE=6 };
typedef struct {
    float rpm,load,boost,peak,release,cut,volume,cabin;
    float lowPos,midPos,pulse,pipe,bass,dc,muffled;
    float ventPos,ventRate,ventBody,ventTop,popPos,burble;
    unsigned valve,vents;
    int gear,lockout;
    BOOL started;
} Motor;

static float motorValve(Motor *m,const MotorBank *b){
    if(!m->release)return 0;
    float p=m->ventPos;
    // Both the chirp and its soft air tail come from the installed turbo
    // recordings. Let the recording supply the flutter, once per lift.
    float air=motorAt(&b->valve[2],p*.91f);
    float chirp=motorAt(&b->valve[m->valve],p);
    float attack=vehicleUnit(p/245.f);
    float tail=vehicleUnit((30100-p)/18000.f);
    float signal=(chirp*.59f+air*.51f)*attack*tail;
    m->ventPos+=m->ventRate*(1.07f-.23f*vehicleUnit(p/19600));
    m->ventBody+=.060f*(signal-m->ventBody);
    m->ventTop+=.47f*(signal-m->ventTop);
    if(p>=31200)m->release=0;
    return (m->ventTop-.82f*m->ventBody)*m->release;
}

static void motorMix(Motor *m,const MotorBank *b,const VehicleState *v,float level,float exhaust,
                     float turbo,BOOL interior,short pcm[MOTOR_FRAMES]){
    float rpm=v->soundRpm>0?v->soundRpm:v->rpm;
    if(!m->started){
        m->started=TRUE;m->gear=v->gear;
        m->load=m->peak=v->throttle;m->rpm=rpm;m->cabin=interior?1.f:0;
    }
    float rev=vehicleUnit((v->rpm-1350.f)/4600.f);
    float demand=v->turbo?v->throttle*vehicleUnit((v->rpm-1750.f)/3250.f):0;
    BOOL shift=m->gear!=v->gear;
    BOOL lift=m->peak-v->throttle>.40f;
    if(m->lockout)m->lockout--;
    if((lift || shift) && !m->lockout && m->peak>.52f && m->rpm>2500){
        float force=vehicleUnit((m->rpm-1950)/3650.f)*m->peak;
        if(turbo && v->turbo && m->boost>.28f && (lift || v->gear>m->gear)){
            m->valve=(!shift && force>.7f)?1:0;
            m->release=vehicleUnit((m->boost-.23f)*1.3f)*(shift?.74f:1.f);
            m->ventRate=(shift?1.40f:1.20f)+.13f*force+.058f*(m->vents++%3);
            m->ventPos=m->ventBody=m->ventTop=0;
        }
        m->burble=force*(shift?.45f:1.f);
        m->popPos=0;
        m->cut=shift?1.f:.46f;
        m->boost*=shift?.66f:.44f;
        m->peak=v->throttle;
        m->lockout=28;
    }
    if(!v->turbo)m->boost=m->release=0;
    m->gear=v->gear;
    m->peak=fmaxf(v->throttle,m->peak*.965f);
    for(int i=0;i<MOTOR_FRAMES;i++){
        m->volume+=(level-m->volume)*.0023f;
        m->rpm+=(rpm-m->rpm)*.00115f;
        m->load+=(v->throttle-m->load)*.00072f;
        m->cabin+=((interior?1.f:0)-m->cabin)*.0006f;
        m->boost+=(demand*(1-m->cut)-m->boost)*(demand>m->boost?.000092f:.00013f);
        m->cut*=.99948f;

        // Sample an octave below the native engine to reinforce firing pulses.
        // Leave idle and steady coasting entirely to the native audio.
        float pedal=m->load*(1-m->cut);
        float rate=fminf(10800.f,fmaxf(1700.f,m->rpm));
        float low=motorLoop(&b->low,&m->lowPos,rate/12000.f);
        float mid=motorLoop(&b->mid,&m->midPos,rate/16000.f);
        float body=low*(.67f-.18f*rev)+mid*(.44f+.19f*rev);
        m->dc+=.0045f*(body-m->dc);
        m->pipe+=.108f*(body-m->dc-m->pipe);
        m->bass+=.029f*(m->pipe-m->bass);
        m->pulse+=.000094f*(pedal-m->pulse);
        float punch=vehicleUnit((pedal-m->pulse)*2);
        float drive=(m->pipe+.54f*m->bass)*(1.f+pedal);
        float exhaustNote=drive/(1.f+.77f*fabsf(drive));
        float engine=exhaustNote*pedal*(.37f+.63f*rev+.50f*punch);
        if(m->burble){
            float pop=motorAt(&b->overrun,m->popPos);
            float gain=vehicleUnit(m->popPos/270)*vehicleUnit((11500-m->popPos)/8400);
            engine+=.64f*m->burble*gain*pop;
            m->popPos+=.93f;
            if(m->popPos>11500)m->burble=0;
        }
        float sample=engine*exhaust*.181f+motorValve(m,b)*turbo*.124f;
        m->muffled+=.22f*(sample-m->muffled);
        sample+=m->cabin*(.82f*m->muffled-sample)*.81f;
        sample*=m->volume;
        pcm[i]=(short)(32760.f*sample/(1.f+fabsf(sample)));
    }
    if(m->cut<.00001f)m->cut=0;
    if(!demand && m->boost<.00001f)m->boost=0;
    if(!v->throttle && m->load<.00001f)m->load=0;
    if(!interior && m->cabin<.00001f)m->cabin=0;
    if(!m->load && m->pulse<.00001f)m->pulse=0;
}

#ifndef RCX_MOTOR_MIX_ONLY
#include <mmsystem.h>
// A small polling queue keeps mixer state on the game thread. No callback
// can outlive the device. If Present stalls the output drains in <=60 ms.
typedef struct {
    Motor mix;
    MotorBank bank;
    HMODULE library;
    HWAVEOUT device;
    WAVEHDR blocks[MOTOR_QUEUE];
    short samples[MOTOR_QUEUE][MOTOR_FRAMES];
    __typeof__(&waveOutOpen) open;
    __typeof__(&waveOutWrite) write;
    __typeof__(&waveOutReset) reset;
    __typeof__(&waveOutPrepareHeader) prepare;
    __typeof__(&waveOutUnprepareHeader) unprepare;
    __typeof__(&waveOutClose) close;
    unsigned next;
    BOOL playing,failed;
    float exhaust,turbo;
} MotorAudio;

static void motorStop(MotorAudio *a){
    if(!a->playing)return;
    a->reset(a->device);
    a->playing=FALSE;
    a->next=0;
    memset(&a->mix,0,sizeof(a->mix));
}
static void motorDrop(MotorAudio *a){
    motorStop(a);
    if(a->device){
        for(int i=0;i<MOTOR_QUEUE;i++)
            if(a->blocks[i].dwFlags&WHDR_PREPARED)
                a->unprepare(a->device,a->blocks+i,sizeof(WAVEHDR));
        a->close(a->device);
        a->device=NULL;
    }
    motorFreeBank(&a->bank);
    if(a->library){FreeLibrary(a->library);a->library=NULL;}
}
static BOOL motorOpen(MotorAudio *a){
    WAVEFORMATEX fmt={WAVE_FORMAT_PCM,1,MOTOR_RATE,MOTOR_RATE*2,2,16,0};
    a->library=LoadLibraryExW(L"winmm.dll",NULL,LOAD_LIBRARY_SEARCH_SYSTEM32);
    if(!a->library)goto fail;
#define RCX_WAVE(member,proc) \
    a->member=(__typeof__(a->member))GetProcAddress(a->library,#proc); if(!a->member)goto fail
    RCX_WAVE(open,waveOutOpen);
    RCX_WAVE(write,waveOutWrite);
    RCX_WAVE(prepare,waveOutPrepareHeader);
    RCX_WAVE(unprepare,waveOutUnprepareHeader);
    RCX_WAVE(reset,waveOutReset);
    RCX_WAVE(close,waveOutClose);
#undef RCX_WAVE
    if(a->open(&a->device,WAVE_MAPPER,&fmt,0,0,CALLBACK_NULL)!=MMSYSERR_NOERROR)goto fail;
    for(int i=0;i<MOTOR_QUEUE;i++){
        WAVEHDR *b=a->blocks+i;
        b->lpData=(LPSTR)a->samples[i];
        b->dwBufferLength=sizeof(a->samples[i]);
        if(a->prepare(a->device,b,sizeof(*b))!=MMSYSERR_NOERROR)goto fail;
    }
    return TRUE;
fail:
    motorDrop(a);
    a->failed=TRUE;
    return FALSE;
}
static void motorInit(MotorAudio *a){
    memset(a,0,sizeof(*a));
    const char *path=".\\RCX-Graphics.ini";
    a->exhaust=vehicleUnit(.01f*(int)GetPrivateProfileIntA("Sound","Exhaust",0,path));
    a->turbo=vehicleUnit(.01f*(int)GetPrivateProfileIntA("Sound","Turbo",0,path));
}
static void motorFrame(MotorAudio *a,const VehicleState *v,float level,BOOL interior){
    if(!v || !(v->rpm>350) || !(level>0) || a->failed || (!a->exhaust && !(a->turbo && v->turbo))){
        motorStop(a);return;
    }
    if(!a->bank.loaded || a->bank.id!=v->bank){
        motorStop(a);
        motorSelect(&a->bank,v->bank);
    }
    if(!a->device && !motorOpen(a))return;
    a->playing=TRUE;
    for(int i=0;i<MOTOR_QUEUE;i++){
        WAVEHDR *b=a->blocks+a->next;
        if(b->dwFlags&WHDR_INQUEUE)break;
        motorMix(&a->mix,&a->bank,v,vehicleUnit(level),a->exhaust,a->turbo,interior,a->samples[a->next]);
        if(a->write(a->device,b,sizeof(*b))!=MMSYSERR_NOERROR){
            motorDrop(a);a->failed=TRUE;return;
        }
        a->next=(a->next+1)%MOTOR_QUEUE;
    }
}
#endif
