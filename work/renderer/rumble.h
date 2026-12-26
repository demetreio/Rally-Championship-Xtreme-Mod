// XInput motor commands persist until replaced. Never leave a pad buzzing
// if the game stops polling input while paused, loading or switching windows.
#ifndef RCX_RUMBLE_H
#define RCX_RUMBLE_H
#include "telemetry.h"
#include <xinput.h>

typedef DWORD (WINAPI *PadSetState)(DWORD,XINPUT_VIBRATION*);
static PadSetState padSetState;
static SRWLOCK motorLock=SRWLOCK_INIT;
static HANDLE motorTimer;
typedef struct {
    int player;
    DWORD tick;
    float speed,slip,impact;
    XINPUT_VIBRATION sent;
} MotorState;
static MotorState motors;

static void motorReset(void){
    if(motors.sent.wLeftMotorSpeed || motors.sent.wRightMotorSpeed){
        XINPUT_VIBRATION off={0};
        padSetState(motors.player-1,&off);
    }
    motors=(MotorState){0};
}
static VOID CALLBACK motorTimeout(PVOID unused,BOOLEAN expired){
    (void)unused;(void)expired;
    AcquireSRWLockExclusive(&motorLock);
    if(motors.player && GetTickCount()-motors.tick>=180)motorReset();
    ReleaseSRWLockExclusive(&motorLock);
}
static void padRumbleStop(void){
    AcquireSRWLockExclusive(&motorLock);
    motorReset();
    HANDLE timer=motorTimer;
    motorTimer=NULL;
    ReleaseSRWLockExclusive(&motorLock);
    if(timer)DeleteTimerQueueTimer(NULL,timer,INVALID_HANDLE_VALUE);
}

static void padRumble(int player,float strength,DWORD now){
    if(!padSetState)return;
    VehicleState car;
    if(!player || strength<=0 || !vehicleRead(&car)){
        padRumbleStop();
        return;
    }
    AcquireSRWLockExclusive(&motorLock);
    DWORD dt=now-motors.tick;
    if(player!=motors.player || dt>=180){
        motorReset();
        motors.player=player;
        motors.speed=car.speed;
        dt=16;
    }
    if(dt>=16){
        // Fast attack and a softer release during a sustained drift. Only a
        // sudden loss of speed well beyond normal braking adds a heavy thump.
        motors.slip+=(car.slip-motors.slip)*dt/(dt+(car.slip>motors.slip?16.f:42.f));
        float hit=vehicleUnit((motors.speed-car.speed-1.8f-.03f*dt)/9.f);
        motors.impact=vehicleUnit(motors.impact-dt/145.f);
        if(hit>motors.impact)motors.impact=hit;
        motors.speed=car.speed;
        motors.tick=now;
        if(motors.slip<.02f)motors.slip=0;
        float pulse=.95f-.006f*fabsf((float)(now&127)-64.f);
        XINPUT_VIBRATION next={
            (WORD)(65535*strength*vehicleUnit(.65f*motors.slip+motors.impact)),
            (WORD)(65535*strength*vehicleUnit(pulse*motors.slip+.30f*motors.impact))
        };
        if(next.wLeftMotorSpeed!=motors.sent.wLeftMotorSpeed ||
           next.wRightMotorSpeed!=motors.sent.wRightMotorSpeed){
            // Do not start the motors if the safety timer could not start.
            if(!motorTimer && !CreateTimerQueueTimer(&motorTimer,NULL,motorTimeout,NULL,60,60,WT_EXECUTEDEFAULT))
                motorTimer=NULL;
            if(motorTimer && padSetState(player-1,&next)==ERROR_SUCCESS)motors.sent=next;
            else motorReset();
        }
    }
    ReleaseSRWLockExclusive(&motorLock);
}
#endif
