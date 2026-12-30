// The race controller gives us the surface even for installs without scenery.
// Use the rendered terrain only as a fallback if the game layout cannot be verified.
static BOOL driveLayout(void){
    if(!vehicleLayout())return FALSE;
    const BYTE *exe=(const BYTE*)GetModuleHandleW(NULL);
    const IMAGE_NT_HEADERS *pe=(const IMAGE_NT_HEADERS*)(exe+((const IMAGE_DOS_HEADER*)exe)->e_lfanew);
    if(!courseLayout(exe,pe->OptionalHeader.SizeOfImage))return FALSE;
    if(rcxClassic()){
        return !memcmp(exe+0x7f620,"\xa1\x74\x85\x66\x00\x85\xc0",7) &&
            !memcmp(exe+0x7f630,"\xd9\x04\x8d\x60\x3d\x65\x00",7) &&
            !memcmp(exe+0x32c00,"\xa1\x10\x72\x60\x00\xc3",6) &&
            !memcmp(exe+0x7e910,"\xa1\x58\x3d\x65\x00\x85\xc0",7) &&
            !memcmp(exe+0x5a436,"\xa1\xec\x85\x4a\x00",5);
    }
    return !memcmp(exe+0x7fc90,"\xa1\xe4\x24\x68\x00\x85\xc0",7) &&
        !memcmp(exe+0x7fca0,"\xd9\x04\x8d\xd0\xdc\x66\x00",7) &&
        !memcmp(exe+0x343f0,"\xa1\x08\xe2\x61\x00\xc3",6) &&
        !memcmp(exe+0x7ef80,"\xa1\xc8\xdc\x66\x00\x85\xc0",7);
}

static void driveFrame(Dev *d){
    DWORD now=GetTickCount();
    BOOL paused=d->pause.paused && *d->pause.paused;
#ifdef RCX_CONTROLS
    // Launchers using the original controls have no post-input callback.
    if(paused && !padReady && FIELD(RCX_ADDR(0x61e9dc,0x607a0c))==RACE_SCREEN)restartPoll();
    // A restart reloads the same course without passing through the garage.
    if(restart.clean){
        d->dirt=(CarDirt){.enabled=d->dirt.enabled,.tick=now};
        d->tracked=FALSE;
        restart.clean=FALSE;
    }
#endif
    Verge *v=d->verge;
    BOOL terrain=v && v->painted && v->frame==d->frame;
    UINT course=0;
    BOOL replay=FALSE;
    if(d->liveCar){
        DWORD mask=racingCourse();
        for(;mask;mask>>=1)course++;
        replay=course && FIELD(RCX_ADDR(0x61e208,0x607210))==1 && FIELD(RCX_ADDR(0x66dcc8,0x653d58))!=0;
    }else if(terrain)course=v->number;
    else if(d->world>65 || paused)course=d->dirt.course;

    DWORD pid=0;
    HWND fg=GetForegroundWindow();
    if(fg)GetWindowThreadProcessId(fg,&pid);
    BOOL active=course && !paused && !replay && pid==GetCurrentProcessId() && !IsIconic(fg);
    VehicleState car={0};
    BOOL live=active && d->liveCar && vehicleRead(&car);
    float speed=live?car.speed:-1;
    if(terrain && !d->liveCar && active){
        // Discard camera cuts. Distances are in metres in terrain space.
        DWORD dt=now-d->dirt.tick;
        float x=v->cx-d->lastX,z=v->cz-d->lastZ;
        if(d->tracked && dt && dt<200 && course==d->dirt.course)
            speed=1000.f*sqrtf(x*x+z*z)/dt;
        d->lastX=v->cx;d->lastZ=v->cz;
        d->tracked=TRUE;
    }else d->tracked=FALSE;
    dirtFrame(&d->dirt,course,!active,speed,car.slip,now);

    float volume=0;
    BOOL cockpit=FALSE;
    if(live && FIELD(RCX_ADDR(0x6824e4,0x668574))){
        // Match the native effects channel and camera selection.
        volume=RCX_FIELD(float,RCX_ADDR(0x66dcd0,0x653d60));
        int camera=FIELD(RCX_ADDR(0x4b8e7c,0x4a85ec));
        cockpit=camera==4 || camera==5;
    }
    motorFrame(&d->audio,live?&car:NULL,volume,cockpit);
}
