// Read on the game thread only. The active car and its physics object are
// replaced when changing stages. Never cache either pointer between polls.
#ifndef RCX_TELEMETRY_H
#define RCX_TELEMETRY_H
#include "layout.h"
#include <windows.h>
#include <stdint.h>
#include <math.h>
#include <string.h>

typedef struct {
    float speed,slip,rpm,throttle; // m/s, 0..1, rev/min, 0..1
    int gear;
    BOOL turbo;
    unsigned bank;
    float soundRpm;
} VehicleState;

#ifndef RCX_FIELD
#define RCX_FIELD(type,addr) (*(volatile type *)(uintptr_t)(addr))
#endif
#ifndef RCX_TEST_VEHICLE
static BOOL vehicleLayout(void){
    // Check the player list accessor, tyre calculation and engine lookup.
    const BYTE *exe=(const BYTE*)GetModuleHandleW(NULL);
    if((uintptr_t)exe!=0x400000)return FALSE;
    const IMAGE_NT_HEADERS *pe=(const IMAGE_NT_HEADERS*)(exe+((const IMAGE_DOS_HEADER*)exe)->e_lfanew);
    if(rcxClassic()){
        return pe->OptionalHeader.SizeOfImage>=0x207184 &&
            !memcmp(exe+0x2fd45,"\xb9\x80\x71\x60\x00\x8b\xfa\xe8\x5f\xe6\x02\x00",12) &&
            !memcmp(exe+0x5e3b0,"\x8b\x01\x8b\x40\x04\xc3",6) &&
            !memcmp(exe+0x26567,"\xd9\x46\x3c\xd8\xa6\x88\x00\x00\x00",9) &&
            !memcmp(exe+0x2befa,"\x8b\x43\x20\x8b\x90\x30\x06\x00\x00",9);
    }
    return pe->OptionalHeader.SizeOfImage>=0x21e174 &&
        !memcmp(exe+0x31567,"\xb9\x70\xe1\x61\x00\xe8\x4f\xf3\xfd\xff",10) &&
        !memcmp(exe+0x28575,"\xd9\x46\x3c\xd8\xa6\x88\x00\x00\x00",9) &&
        !memcmp(exe+0x2d8fc,"\x8b\x43\x20\x8b\x90\x30\x06\x00\x00",9);
}
static BOOL vehicleReadable(DWORD address,DWORD size){
    if(address<0x10000 || (address&3) || address>UINT32_MAX-size)return FALSE;
    MEMORY_BASIC_INFORMATION region;
    if(!VirtualQuery((void*)(uintptr_t)address,&region,sizeof(region)) ||
       region.State!=MEM_COMMIT || (region.Protect&(PAGE_NOACCESS|PAGE_GUARD)))return FALSE;
    return address+size-(uintptr_t)region.BaseAddress<=region.RegionSize;
}
#endif

static float vehicleUnit(float x){return !(x>0)?0:x>=1?1:x;}

static float vehicleSlip(DWORD body,float speed){
    // RCX's skid marks (0x428575) use load times squared tyre slip velocity.
    // Fade in before the native 0.02 threshold so the driver feels grip fade.
    float peak=0;
    BOOL grounded=FALSE;
    for(int i=0;i<4;i++){
        DWORD wheel=body+0x144+i*0x11c;
        float load=RCX_FIELD(float,wheel+0x58);
        if(!(load>0))continue;
        grounded=TRUE;
        float side=RCX_FIELD(float,wheel+0x8c);
        float spin=(RCX_FIELD(float,wheel+0x3c)-RCX_FIELD(float,wheel+0x88))*RCX_FIELD(float,wheel+0x40);
        float power=load*(side*side+spin*spin);
        if(power>peak)peak=power;
    }
    if(!grounded)return 0;
    float slip=vehicleUnit((peak-.0008f)/.0192f);
    // Also feel broadside movement even when the wheels are rolling freely.
    // Compare the horizontal velocity and forward vectors used at 0x42de29.
    float vx=RCX_FIELD(float,body+0xa4),vz=RCX_FIELD(float,body+0xac);
    float fx=RCX_FIELD(float,body+0xc8),fz=RCX_FIELD(float,body+0xd0);
    float norm=(vx*vx+vz*vz)*(fx*fx+fz*fz);
    if(norm>0){
        float sine=fabsf(vx*fz-vz*fx)/sqrtf(norm);
        float slide=vehicleUnit((sine-.09f)/.32f)*vehicleUnit((speed-1)/7);
        if(slide>slip)slip=slide;
    }
    return slip;
}

static BOOL vehicleRead(VehicleState *out){
    static int supported=-1;
    *out=(VehicleState){0};
    if(supported<0)supported=vehicleLayout();
    if(!supported)return FALSE;

    // Same first local driver as the game (0x4315a0). Skip ghost/AI cars.
    DWORD car=RCX_ADDR(0x61e170,0x607180);
    for(int i=0;i<32;i++){
        DWORD link=RCX_FIELD(DWORD,car);
        if(!vehicleReadable(link,8))return FALSE;
        car=RCX_FIELD(DWORD,link+4);
        if(!vehicleReadable(car,0x70))return FALSE;
        BYTE flags=RCX_FIELD(BYTE,car+0x6c);
        if((flags&6)!=6)continue;
        if(flags&0x40)return FALSE;
        DWORD body=RCX_FIELD(DWORD,car+0x20);
        if(!vehicleReadable(body,0x634))return FALSE;
        DWORD spec=RCX_FIELD(DWORD,body+0x630);
        if(!vehicleReadable(spec,0x20))return FALSE;
        float speed=fabsf(RCX_FIELD(float,body+0x5e4))*100;
        float rpm=RCX_FIELD(float,body+0x5d0)*(6000.f/6.283185307f);
        if(!(speed<=180 && rpm>=0 && rpm<=24000))return FALSE;
        out->speed=speed;
        out->slip=vehicleSlip(body,speed);
        out->rpm=rpm;
        out->throttle=vehicleUnit(RCX_FIELD(float,body+0x5bc));
        out->gear=RCX_FIELD(int,body+0x5d8);
        out->turbo=!!(RCX_FIELD(BYTE,spec+0x1c)&0x10);
        // Use the sound bank and RPM calibration selected by the native
        // engine mixer. Keep physical RPM for the boost and slip logic.
        DWORD bank=RCX_FIELD(DWORD,spec+0x18);
        out->bank=bank<16?bank:0;
        out->soundRpm=rpm;
        if(vehicleReadable(spec,0x2a0)){
            float span=RCX_FIELD(float,spec+0x298),idle=RCX_FIELD(float,spec+0x29c);
            if(span>=5000 && span<=15000 && idle>=500 && idle<=3000)
                out->soundRpm=fmaxf(1000.f,(rpm-1500.f)/9000.f*span+idle);
        }
        return TRUE;
    }
    return FALSE;
}
#endif
