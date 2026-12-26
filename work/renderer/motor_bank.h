// Use the player's installed sound set. No WAVs are bundled with the mod.
// RCX selects its bank using car spec +0x18, not the name on the livery.
#include <stdio.h>
#include <stdlib.h>

static const char *const motorNames[]={
    NULL,"sub","mini","civ","evo","hyu","lanc","peu","seat","audi","micra",
    "prod","ford","vaux","peug","hyun"
};
typedef struct {
    short *pcm;
    unsigned count;
    float gain;
} MotorClip;
typedef struct {
    MotorClip valve[3],overrun,low,mid;
    unsigned id;
    BOOL loaded;
} MotorBank;

static void motorFreeClip(MotorClip *c){
    free(c->pcm);
    *c=(MotorClip){0};
}
static void motorFreeBank(MotorBank *bank){
    for(int i=0;i<3;i++)motorFreeClip(bank->valve+i);
    motorFreeClip(&bank->overrun);
    motorFreeClip(&bank->low);
    motorFreeClip(&bank->mid);
    *bank=(MotorBank){0};
}

// Bounded RIFF reader for the original mono, 16-bit PCM effects. Skip LIST
// chunks and other metadata. Missing or edited assets simply omit a layer.
static BOOL motorWave(FILE *f,MotorClip *c,DWORD rate){
    DWORD header[3],chunk[2];
    if(fread(header,sizeof(header),1,f)!=1 || header[0]!=0x46464952 ||
       header[2]!=0x45564157 || header[1]<36 || header[1]>2*1024*1024)return FALSE;
    DWORD remaining=header[1]-4;
    BOOL format=FALSE;
    while(remaining>=8 && fread(chunk,sizeof(chunk),1,f)==1){
        remaining-=8;
        DWORD len=chunk[1];
        if(len>remaining || len+(len&1)>remaining)return FALSE;
        remaining-=len+(len&1);
        if(chunk[0]==0x20746d66){
            DWORD fmt[4];
            if(len<16 || fread(fmt,sizeof(fmt),1,f)!=1 ||
               fmt[0]!=0x10001 || fmt[1]!=rate || fmt[2]!=rate*2 || fmt[3]!=0x100002)return FALSE;
            format=TRUE;
            len-=16;
        }else if(chunk[0]==0x61746164){
            if(!format || len<4096 || len>rate*12 || (len&1))return FALSE;
            short *p=malloc(len);
            if(!p || fread(p,len,1,f)!=1){free(p);return FALSE;}
            unsigned n=len/2;
            double sum=0;
            for(unsigned i=0;i<n;i++)sum+=(double)p[i]*p[i];
            if(sum<n*256.0){free(p);return FALSE;}
            c->pcm=p;c->count=n;
            c->gain=(float)(1./fmax(5500.,sqrt(sum/n)));
            return TRUE;
        }
        if(fseek(f,(long)(len+(len&1)),SEEK_CUR))return FALSE;
    }
    return FALSE;
}
static void motorLoadClip(MotorClip *c,const char *name,DWORD rate){
    FILE *f=fopen(name,"rb");
    if(f){motorWave(f,c,rate);fclose(f);}
}
static void motorSelect(MotorBank *b,unsigned id){
    if(id>=sizeof(motorNames)/sizeof(*motorNames))id=0;
    if(!b->loaded){
        motorLoadClip(&b->valve[0],"Sound\\Car\\turbo1.wav",44100);
        motorLoadClip(&b->valve[1],"Sound\\Car\\turbo2.wav",44100);
        motorLoadClip(&b->valve[2],"Sound\\Car\\turbo3.wav",44100);
        motorLoadClip(&b->overrun,"Sound\\Car\\pops.wav",44100);
        b->loaded=TRUE;
    }
    if(id==b->id)return;
    motorFreeClip(&b->low);motorFreeClip(&b->mid);
    b->id=id;
    if(!id)return;
    char path[96];
    const char *name=motorNames[id];
    for(int rpm=3000;rpm<=4000;rpm+=1000){
        snprintf(path,sizeof(path),"Sound\\cars\\%s\\%s_%d_1_ext.wav",name,name,rpm);
        motorLoadClip(rpm==3000?&b->low:&b->mid,path,22050);
    }
}

static float motorAt(const MotorClip *clip,float pos){
    if(!(pos>=0 && pos+1<clip->count))return 0;
    unsigned i=(unsigned)pos;
    return (clip->pcm[i]+(pos-i)*(clip->pcm[i+1]-clip->pcm[i]))*clip->gain;
}
static float motorLoop(const MotorClip *clip,float *pos,float step){
    if(!clip->count)return 0;
    // Some original loops have a large jump at the seam. Crossfade 16 ms.
    const float join=352;
    float end=(float)clip->count-1;
    float y=motorAt(clip,*pos);
    float head=*pos-(end-join);
    if(head>=0)y+=(motorAt(clip,head)-y)*(head/join);
    *pos+=step;
    if(*pos>=end)*pos-=end-join;
    return y;
}
