// The shared Scottish form has the car ID in the track field. Read its
// live country and local slot even after leaving the stage selector.
static int geCourse(void){
    if(!ge.enabled || FIELD(0x68ce70)!=2)return -1;
    int slot=FIELD(0x68ce68);
    return slot==4?0:slot==5 && ge.second?1:-1;
}
static BOOL geIntro(void){
    return geCourse()>=0 && FIELD(0x61e9dc)==0x51;
}

static IDirect3DTexture8 *gePoster(IDirect3DDevice8 *device,int course,UINT part){
    DWORD bit=1u<<(3*course+part);
    if(ge.attempted&bit)return ge.poster[course][part];
    ge.attempted|=bit;
    static const char *names[][3]={
        {"FrontEnd\\stagegeo 1.tex","FrontEnd\\stagegeo 2.tex","FrontEnd\\Tracks\\RallyGeorgia.tex"},
        {"FrontEnd\\stagegeo2 1.tex","FrontEnd\\stagegeo2 2.tex","FrontEnd\\Tracks\\RallyGeorgia2.tex"}
    };
    FILE *f=fopen(names[course][part],"rb");
    if(!f)return NULL;
    DWORD header[6];
    UINT w=part==2?512:1024,h=part==2?512:2048;
    IDirect3DTexture8 *t=NULL;
    // The title never minifies below the top level in the target modes.
    BOOL ok=fread(header,4,6,f)==6 && header[0]==0xda7adde && header[1]==1 &&
        header[2]==w && header[3]==h && header[4]==D3DFMT_A8R8G8B8 &&
        SUCCEEDED(CALL(device,CreateTexture,w,h,1,0,D3DFMT_A8R8G8B8,D3DPOOL_MANAGED,&t));
    if(ok){
        D3DLOCKED_RECT b;
        ok=SUCCEEDED(CALL(t,LockRect,0,&b,NULL,0));
        if(ok){
            ok=b.pBits && b.Pitch>=(int)w*4;
            for(UINT row=0;ok && row<h;row++)
                ok=fread((BYTE*)b.pBits+row*b.Pitch,4,w,f)==w;
            CALL(t,UnlockRect,0);
        }
    }
    fclose(f);
    if(!ok){FREECOM(t);return NULL;}
    ge.poster[course][part]=t;
    trace("Georgian Rally: loaded %s",names[course][part]);
    return t;
}

// Cache the result on each game texture. Sample three spans of the original
// colour data once so that the native entrance and exit animations still work.
static int gePanel(IDirect3DBaseTexture8 *base){
    static const GUID id={0x917722b9,0x927c,0x4d95,{0x8c,0xb7,0x87,0x1f,0x49,0x0b,0x50,0x9a}};
    int part=-1;
    DWORD bytes=sizeof(part);
    if(SUCCEEDED(CALL(base,GetPrivateData,&id,&part,&bytes)))return part;
    if(CALL(base,GetType)!=D3DRTYPE_TEXTURE)return -1;
    IDirect3DTexture8 *t=(IDirect3DTexture8*)base;
    D3DSURFACE_DESC s;
    if(FAILED(CALL(t,GetLevelDesc,0,&s)))return -1;
    // FrontEnd/MousePointer.tex uses a square 32 px image. RCX may upload
    // either reduced mip as level zero, depending on the texture setting.
    BOOL pointer=s.Format==D3DFMT_A8R8G8B8 && s.Height==s.Width &&
                 (s.Width==32 || s.Width==16 || s.Width==8);
    if(pointer || ((s.Format==D3DFMT_A8R8G8B8 || s.Format==D3DFMT_X8R8G8B8) &&
       (s.Width==256 || s.Width==128 || s.Width==64) &&
       (s.Height==s.Width*2 || s.Height==s.Width))){
        D3DLOCKED_RECT b;
        if(FAILED(CALL(t,LockRect,0,&b,NULL,D3DLOCK_READONLY)))return -1;
        DWORD key=2166136261u;
        if(b.pBits && b.Pitch>=(int)s.Width*4){
            UINT start=pointer?0:s.Width*2, length=pointer?s.Width*4:32;
            for(UINT i=3;i<=5;i++){
                const BYTE *p=(BYTE*)b.pBits+(s.Height*i/8)*b.Pitch+start;
                for(UINT j=0;j<length;j++)key=(key^p[j])*16777619u;
            }
        }
        CALL(t,UnlockRect,0);
        static const DWORD keys[][3]={
            {0xadaadd21,0xb82a5fb9,0x20ec2a35},
            {0x010ab22a,0x6ae5b9e1,0xbc699663},
            {0x9fc1f2e9,0x1dccb873,0xadcf21d0}
        };
        if(pointer){
            static const DWORD cursorKeys[]={0x514aad6f,0xc02a4977,0x671a4b86};
            if(key==cursorKeys[s.Width==32?0:s.Width==16?1:2])part=3;
        }else{
            UINT level=s.Width==256?0:s.Width==128?1:2;
            for(int i=0;i<3;i++)
                if((s.Height==s.Width)==(i==2) && keys[level][i]==key)part=i;
        }
    }
    CALL(base,SetPrivateData,&id,&part,sizeof(part),0);
    return part;
}

static IDirect3DBaseTexture8 *geTexture(Dev *d,IDirect3DBaseTexture8 *base){
    if(!base || !ge.enabled)return base;
    int screen=FIELD(0x61e9dc);
    BOOL menu=screen==0x57 || screen==0x58;
    if(!menu && screen!=0x51 && screen!=0x45 && screen!=0x43)return base;
    int course=geCourse();
    if(!menu && course<0)return base;
    int part=gePanel(base);
    if(part==3 && menu && d->main && d->ui && !ge.prepared)
        geBeforePointer(d,screen);
    if(screen==0x58 || course<0 || part<0 || part>2 || (part!=2 && screen!=0x51))return base;
    IDirect3DTexture8 *t=gePoster(d->real,course,part);
    if(!t)return base;
    ge.panels|=1u<<(3*course+part);
    return (IDirect3DBaseTexture8*)t;
}

// On drivers that convert menu textures to a different format, the signatures
// above are unavailable. Cover the two panels only while the intro is at rest.
static void geStill(Dev *d,float frame){
    int course=geCourse();
    if(course<0)return;
    IDirect3DDevice8 *r=d->real;
    float w=frame*256/800,h=d->rh*271.f/600;
    float x=(d->rw-frame)*.5f+frame*144/800-.5f,y=d->rh*164.f/600-.5f;
    float v0=120.f/512,v1=391.f/512;
    for(UINT i=0;i<2;i++,x+=w){
        IDirect3DTexture8 *t=gePoster(r,course,i);
        if(!t)continue;
        CALL(r,SetTexture,0,(IDirect3DBaseTexture8*)t);
        Quad q[4]={{x,y,.5f,1,0,v0},{x+w,y,.5f,1,1,v0},{x,y+h,.5f,1,0,v1},{x+w,y+h,.5f,1,1,v1}};
        CALL(r,DrawPrimitiveUP,D3DPT_TRIANGLESTRIP,2,q,sizeof(Quad));
    }
}
