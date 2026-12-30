// The menu checks the saved availability flags after archive discovery.
// Both editions reserve spare flags, but normal progression never unlocks
// additional cars. Identify each supported roster before using those slots.
typedef struct {
    volatile DWORD *available,*impreza,*mustang;
    unsigned count;
} Garage;

static BOOL garageFind(Garage *g,const BYTE *exe){
    const IMAGE_NT_HEADERS *pe=(const IMAGE_NT_HEADERS*)(exe+((const IMAGE_DOS_HEADER*)exe)->e_lfanew);
    unsigned table=RCX_ADDR(0x2c0000,0x2a5000);
    if(pe->OptionalHeader.SizeOfImage!=table+0x6000 ||
       FIELD(exe+RCX_ADDR(0x776b2,0x76bb2))!=(int)(0x400000+table) ||
       memcmp(exe+RCX_ADDR(0x51590,0x508c0),RCX_ADDR("\xb8\xe0\x93\x6b\x00\xc3","\xb8\xc0\xf2\x69\x00\xc3"),6))return FALSE;

    const BYTE *path=exe+RCX_ADDR(0xb4568,0xa3d70);
    BOOL combined=!memcmp(path,"Global30.dat",13);
    BOOL mustang=combined || !memcmp(path,"Global65.dat",13);
    BOOL impreza=combined || !memcmp(path,"Global04.dat",13);
    if(!mustang && !impreza)return FALSE;
    unsigned count=combined?2:1, names=mustang?0x5820:0x4f20;
    const BYTE *rows=exe+table;
    if(FIELD(exe+RCX_ADDR(0x776b2,0x76bb2)+35)!=(int)(0x400000+table+(28+count)*696))return FALSE;
    for(unsigned j=0;j<count;j++){
        BOOL sti=impreza && j==0;
        const BYTE *row=rows+(28+j)*696;
        unsigned name=names+j*0x40;
        if(FIELD(row)!=(int)(28+j) || FIELD(row+4)!=(sti?3:4) ||
           FIELD(row+16)!=(int)(0x400000+table+name) ||
           memcmp(rows+name,sti?"subaru impreza04":"ford mustang65",sti?17:15))return FALSE;
    }

    g->available=(volatile DWORD*)(exe+RCX_ADDR(0x2b93e0,0x29f2c0)+0xf8+28*4);
    g->count=count;
    // Both language loaders allocate 1002 pointers for 992 stock strings.
    // Only assign the extra 5-line descriptions on a verified allocation.
    const BYTE *alloc=exe+RCX_ADDR(0x47b50,0x469ea);
    if(alloc[0]==RCX_ADDR(0xb9,0x68) && FIELD(alloc+1)==1002*4 &&
       alloc[10]==0xa3 && FIELD(alloc+11)==RCX_ADDR(0x6b9a10,0x69f8f0)){
        volatile DWORD *specs=(volatile DWORD*)(rows+(mustang?0x5200:0x5000)+28*4);
        if(impreza && specs[0]==750 && *(const float*)(rows+28*696+0x28)==1.28f)g->impreza=specs;
        if(mustang && specs[count-1]==740)g->mustang=specs+count-1;
    }
    return TRUE;
}

// Keep localized power units. Refill the reserved slots after language
// changes and only then publish each index, leaving the donors untouched.
static void garageSpecs(const Garage *g,const char **text){
    enum { ford=992, subaru=997 };
    static char power[32];
    if(g->impreza){
        const char *label=text?text[752]:NULL;
        if(!label || strncmp(label,"300 ",4) || strlen(label)>=sizeof(power) ||
           !text[750] || !text[751] || !text[753] || !text[754]){
            *g->impreza=750;
        }else{
            memcpy(power,label,strlen(label)+1);
            power[1]='2';
            for(int k=0;k<5;k++)text[subaru+k]=(k==2)?power:text[750+k];
            *g->impreza=subaru;
        }
    }
    if(g->mustang){
        if(!text){*g->mustang=740;return;}
        const char *units=text[742];
        const char *gears="4-speed manual, rear-wheel drive";
        const char *bhp="271 bhp",*ratio="210 bhp/t";
        if(units && !strcmp(units,"270 ch")){
            gears="4 rapports, propulsion";bhp="271 ch";ratio="210 ch/t";
        }else if(units && !strcmp(units,"270 CV de frenada")){
            gears="4 velocidades, eje trasero";bhp="271 CV";ratio="210 CV/t";
        }else if(units && !strcmp(units,"270 CV")){
            gears="4 marce, trazione posteriore";bhp="271 CV";ratio="210 CV/t";
        }else if(units && !strcmp(units,"270 PS")){
            gears="4-Gang, Heckantrieb";bhp="271 PS";ratio="210 PS/t";
        }
        text[ford]="Ford 289 V8 (4.7 L) Fastback";
        text[ford+1]=gears;
        text[ford+2]=bhp;
        // Show the actual game tune in place of the Stratos sprint times.
        text[ford+3]="1290 kg";
        text[ford+4]=ratio;
        *g->mustang=ford;
    }
}

static void garageAvailable(void){
    static Garage g;
    static BOOL checked;
    if(!checked){
        checked=TRUE;
        const BYTE *exe=(const BYTE*)GetModuleHandleW(NULL);
        if((uintptr_t)exe!=0x400000 || !garageFind(&g,exe))return;
    }
    if(g.impreza || g.mustang)garageSpecs(&g,*(const char ***)RCX_ADDR(0x6b9a10,0x69f8f0));
    for(unsigned j=0;j<g.count;j++){
        if(!g.available[j]){
            g.available[j]=1;
            trace("Garage: extra car available in slot %u",28+j);
        }
    }
}
