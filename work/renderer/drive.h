// The race controller gives us the surface even for installs without scenery.
// Use the rendered terrain only as a fallback on the older game layout.
static BOOL driveLayout(void){
    if(!vehicleLayout())return FALSE;
    const BYTE *exe=(const BYTE*)GetModuleHandleW(NULL);
    const IMAGE_NT_HEADERS *pe=(const IMAGE_NT_HEADERS*)(exe+((const IMAGE_DOS_HEADER*)exe)->e_lfanew);
    return pe->OptionalHeader.SizeOfImage>=0x28ce78 &&
        !memcmp(exe+0x53150,"\xb8\x20\xce\x68\x00\xc3",6) &&
        !memcmp(exe+0x651d4,"\x8b\x50\x54\x8b\x48\x50",6) &&
        !memcmp(exe+0x7fc90,"\xa1\xe4\x24\x68\x00\x85\xc0",7) &&
        !memcmp(exe+0x7fca0,"\xd9\x04\x8d\xd0\xdc\x66\x00",7) &&
        !memcmp(exe+0x343f0,"\xa1\x08\xe2\x61\x00\xc3",6) &&
        !memcmp(exe+0x7ef80,"\xa1\xc8\xdc\x66\x00\x85\xc0",7);
}

static void driveFrame(Dev *d){
    DWORD now=GetTickCount();
    BOOL paused=d->pause.paused && *d->pause.paused;
    Verge *v=d->verge;
    BOOL terrain=v && v->painted && v->frame==d->frame;
    UINT course=0;
    BOOL replay=FALSE;
    if(d->liveCar){
        DWORD mask=racingCourse();
        for(;mask;mask>>=1)course++;
        replay=course && FIELD(0x61e208)==1 && FIELD(0x66dcc8)!=0;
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
    if(live && FIELD(0x6824e4)){
        // Match the native effects channel and camera selection.
        volume=RCX_FIELD(float,0x66dcd0);
        int camera=FIELD(0x4b8e7c);
        cockpit=camera==4 || camera==5;
    }
    motorFrame(&d->audio,live?&car:NULL,volume,cockpit);
}
