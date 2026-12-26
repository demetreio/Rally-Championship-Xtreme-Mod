#ifndef RCX_CANOPY_H
#define RCX_CANOPY_H
typedef struct {float x,y,z,yaw;} FanSpot;
#include "fan_positions.h"
// One texel covers 25 cm of the same X/Z plane as the stage mesh. The
// terrain pass samples this lighting field, so it follows banks and crests.
#define CANOPY_SIZE 1024
#define CANOPY_SPAN 256.f
#define CANOPY_SCALE (CANOPY_SIZE/CANOPY_SPAN)
enum { LEAF_EDGE=48, LEAF_VARIANTS=8, LEAF_MAX=80 };

// Bake small, irregular crown silhouettes. A few overlapping branch clusters
// break the outline. Two scales of correlated gaps let sunlight through.
static void canopyLeaves(BYTE *mask,DWORD seed,float strength,float cs,float sn,float aspect){
    float noise[17][17],cx[7],cz[7],inv[7];
    for(int k=0;k<7;k++){
        float a=.897598f*(k+bladeUnit(&seed)*.6f);
        float r=.30f+bladeUnit(&seed)*.24f;
        cx[k]=cosf(a)*r;cz[k]=sinf(a)*r;
        float radius=.42f+bladeUnit(&seed)*.20f;
        inv[k]=1.f/(radius*radius);
    }
    for(int j=0;j<=16;j++)for(int i=0;i<=16;i++)noise[j][i]=bladeUnit(&seed);
    for(int j=0;j<LEAF_EDGE;j++)for(int i=0;i<LEAF_EDGE;i++){
        float x=(i+.5f)*(2.f/LEAF_EDGE)-1.f,z=(j+.5f)*(2.f/LEAF_EDGE)-1.f;
        // Stretch the crown along the cast direction. Rotate the small
        // reusable masks once per bake instead of rotating each stamp.
        float along=cs*x+sn*z,cross=(cs*z-sn*x)*aspect;
        x=along;z=cross;
        float r=x*x+z*z;
        if(r>=1.f){*mask++=0;continue;}
        float density=.70f*bladeSat(1.f-2.2f*r);
        for(int k=0;k<7;k++){
            float u=x-cx[k],v=z-cz[k];
            float q=bladeSat(1.f-(u*u+v*v)*inv[k]);
            density+=q*q;
        }
        int u=i/3,v=j/3;
        float fx=(i%3)*(1.f/3),fz=(j%3)*(1.f/3);
        float a0=noise[v][u]*(1-fx)+noise[v][u+1]*fx;
        float a1=noise[v+1][u]*(1-fx)+noise[v+1][u+1]*fx;
        float leaf=bladeSat(1.95f*(a0+(a1-a0)*fz)+.49f*bladeUnit(&seed)-.53f);
        float coverage=bladeSat(density)*(.13f+leaf*.87f)*bladeSat((1.f-r)*3.2f);
        *mask++=(BYTE)(strength*coverage+.5f);
    }
}

// Use saturating addition in a single channel. Order is independent of the
// material sort and the colour curve later limits overlapping shadows.
static void canopyStamp(BYTE *field,const BYTE *mask,float x,float z,int size){
    int left=(int)floorf(x-.5f*size+.5f),top=(int)floorf(z-.5f*size+.5f);
    int endX=min(left+size,CANOPY_SIZE),endZ=min(top+size,CANOPY_SIZE);
    int start=max(left,0);
    if(start>=endX)return;
    for(int j=max(top,0);j<endZ;j++){
        const BYTE *restrict row=mask+(j-top)*size+(start-left);
        BYTE *restrict out=field+j*CANOPY_SIZE+start;
        for(int i=0;i<endX-start;i++){
            int sum=out[i]+row[i];
            out[i]=(BYTE)min(255,sum);
        }
    }
}

// Resample a crown once per size instead of for every tree. Even the full
// table fits in the unused 3 MiB of the caller's framebuffer during baking.
static BYTE *canopyScaleLeaf(BYTE *scaled,const BYTE *leaf,int size){
    int step=(LEAF_EDGE<<16)/size;
    for(int j=0;j<size;j++){
        const BYTE *row=leaf+((j*step+step/2)>>16)*LEAF_EDGE;
        for(int i=0;i<size;i++)scaled[j*size+i]=row[(i*step+step/2)>>16];
    }
    return scaled;
}

// Soft tapered contact. cs,sn is the long axis in the X/Z plane.
static void canopyFoot(BYTE *field,float x,float z,float a,float b,float cs,float sn,float strength){
    // Complete the ellipse equation in X so long, narrow trunks only
    // touch the span actually covered on each scanline.
    float aa=a*a,bb=b*b,r2=aa*sn*sn+bb*cs*cs;
    float inv=1.f/r2,tilt=(aa-bb)*cs*sn*inv,width2=aa*bb*inv,slope=1.f/width2;
    float radius=sqrtf(r2);
    int top=max(0,(int)(z-radius)),bottom=min(CANOPY_SIZE,(int)(z+radius+1));
    for(int j=top;j<bottom;j++){
        float dz=j+.5f-z;
        float cap=1.f-dz*dz*inv;
        if(cap<=0)continue;
        float half=sqrtf(cap*width2),offset=tilt*dz,mid=x+offset;
        int left=max(0,(int)(mid-half+.5f));
        int right=min(CANOPY_SIZE,(int)(mid+half+.5f));
        BYTE *out=field+j*CANOPY_SIZE;
        for(int i=left;i<right;i++){
            float u=(i+.5f-x)-offset,q=cap-u*u*slope;
            int sum=out[i]+(int)(strength*q*q+.5f);
            out[i]=(BYTE)min(255,sum);
        }
    }
}

// Sub-texel fixed points keep shifts of the atlas bit-exact even near
// world zero, where subtracting a different origin changes float precision.
static float canopySnap(float a){return floorf(a*256.f+.5f)*(1.f/256.f);}

static void bakeCanopy(DWORD *pixels,const Plant *items,DWORD count,int course,
                       float originX,float originZ,float sunX,float sunZ,BOOL spectators){
    // RCX supplies the cast vector divided by its downwards component.
    float length=sqrtf(sunX*sunX+sunZ*sunZ);
    if(!(length<100.f)){sunX=.71f;sunZ=.69f;length=sqrtf(sunX*sunX+sunZ*sunZ);}
    float cs=length>.001f?sunX/length:1.f,sn=length>.001f?sunZ/length:0.f;
    float cast=min(1.38f,length),aspect=1.f+.29f*cast;
    BOOL snow=course>=1 && course<=4, dry=course>=5 && course<=8;
    BOOL georgia=course==25 || course==26;
    // Reuse the output buffer as a light accumulation surface, then expand
    // backwards into opaque colours. No heap allocations or persistent state.
    BYTE *field=(BYTE*)pixels;
    memset(field,0,CANOPY_SIZE*CANOPY_SIZE);
    BYTE foliage[LEAF_VARIANTS][LEAF_EDGE*LEAF_EDGE];
    for(int i=0;i<LEAF_VARIANTS;i++)
        canopyLeaves(foliage[i],0xd63a379fu+341713u*i,dry?87.f:snow?65.f:georgia?72.f:76.f,cs,sn,aspect);
    BYTE *scaled[LEAF_VARIANTS][LEAF_MAX+1]={0},*next=field+CANOPY_SIZE*CANOPY_SIZE;
    _Static_assert(LEAF_VARIANTS*LEAF_MAX*(LEAF_MAX+1)*(2*LEAF_MAX+1)/6<=3*CANOPY_SIZE*CANOPY_SIZE,
                   "Canopy mask cache too big");
    for(DWORD i=0;i<count;i++){
        const Plant *p=items+i;
        if(!(fabsf(p->x-(originX+.5f*CANOPY_SPAN))<.5f*CANOPY_SPAN+30.f &&
             fabsf(p->z-(originZ+.5f*CANOPY_SPAN))<.5f*CANOPY_SPAN+30.f &&
             fabsf(p->x)<10000 && fabsf(p->z)<10000 && fabsf(p->y)<10000 &&
             p->width>0 && p->width<100 && p->height>0 && p->height<100 &&
             fabsf(p->angle)<100 && p->kind<11))continue;
        float x=canopySnap(p->x*CANOPY_SCALE)-originX*CANOPY_SCALE;
        float z=canopySnap(p->z*CANOPY_SCALE)-originZ*CANOPY_SCALE;
        float w=min(12.f,p->width)*CANOPY_SCALE,h=min(24.f,p->height)*CANOPY_SCALE;
        if(p->kind<6){
            float reach=cast*(dry?.57f:snow?.49f:.46f)*h;
            float radius=min(6.f,2.4f+.095f*w);
            canopyFoot(field,x,z,radius*1.17f,radius,cs,sn,118.f);
            if(reach>1.f)canopyFoot(field,x+canopySnap(.5f*cs*reach),z+canopySnap(.5f*sn*reach),
                       .58f*reach+1.f,.26f*radius+.6f,cs,sn,47.f);
            int size=min(LEAF_MAX,(int)(w*1.08f+.19f*cast*h+3.f));
            unsigned variant=(unsigned)(fabsf(p->angle)*883.f+p->height*199.f)%LEAF_VARIANTS;
            if(!scaled[variant][size]){
                scaled[variant][size]=canopyScaleLeaf(next,foliage[variant],size);
                next+=size*size;
            }
            canopyStamp(field,scaled[variant][size],x+canopySnap(cs*reach),z+canopySnap(sn*reach),size);
        }else if(p->kind==10){
            canopyFoot(field,x+canopySnap(.17f*cast*cs*h),z+canopySnap(.17f*cast*sn*h),.65f*w+.8f,.88f*h+.8f,
                       cosf(p->angle),sinf(p->angle),100.f);
        }else{
            float r=.64f*w+.75f;
            canopyFoot(field,x+canopySnap(.25f*cast*cs*h),z+canopySnap(.25f*cast*sn*h),
                       r+.28f*cast*h,r,cs,sn,p->kind==9?118.f:76.f);
        }
    }
    if(spectators && course>=1 && course<=26){
        for(unsigned i=fanOffsets[course-1];i<fanOffsets[course];i++){
            const FanSpot *spot=&fanSpots[i];
            float x=canopySnap(spot->x*CANOPY_SCALE)-originX*CANOPY_SCALE;
            float z=canopySnap(spot->z*CANOPY_SCALE)-originZ*CANOPY_SCALE;
            if(x< -16 || x>CANOPY_SIZE+16 || z< -16 || z>CANOPY_SIZE+16)continue;
            canopyFoot(field,x,z,2.1f,1.6f,cs,sn,104.f);
            float reach=cast*1.6f*CANOPY_SCALE;
            canopyFoot(field,x+canopySnap(.5f*cs*reach),z+canopySnap(.5f*sn*reach),
                       .58f*reach+1.f,1.5f,cs,sn,75.f);
        }
    }
    DWORD tint[272];
    for(int i=0;i<272;i++){
        float shade=122.f*(1.f-expf(-i*(1.f/122.f)));
        // Sky fill keeps shadows bluer, particularly in the Arctic.
        DWORD r=(DWORD)(shade+.5f),g=(DWORD)(shade*(snow?.86f:.94f)+.5f),
              b=(DWORD)(shade*(snow?.65f:.81f)+.5f);
        tint[i]=0xffffffffu-((r<<16)|(g<<8)|b);
    }
    // Subtle broken cloud cover in world coordinates. Fade all modulation
    // smoothly to neutral white in the outer 34 metres, for clamped UVs.
    int edge[CANOPY_SIZE],wave[CANOPY_SIZE],ripple[CANOPY_SIZE];
    for(int i=0;i<CANOPY_SIZE;i++){
        float t=bladeSat(min(i,CANOPY_SIZE-1-i)/(34.f*CANOPY_SCALE));
        edge[i]=(int)(256.f*t*t*(3-2*t)+.5f);
        float x=originX+(i+.5f)/CANOPY_SCALE;
        wave[i]=(int)(96.f*sinf(.064f*x));
        ripple[i]=(int)(62.f*sinf(.143f*x+.72f));
    }
    for(int j=CANOPY_SIZE-1;j>=0;j--){
        float z=originZ+(j+.5f)/CANOPY_SCALE;
        int s=(int)(96.f*sinf(.052f*z+.35f));
        int b=(int)(84.f*sinf(.127f*z));
        for(int i=CANOPY_SIZE-1;i>=0;i--){
            int index=j*CANOPY_SIZE+i;
            int cloud=(15360+wave[i]*s+ripple[i]*b)>>11;
            int amount=field[index]+cloud;
            pixels[index]=tint[(amount*min(edge[i],edge[j])+128)>>8];
        }
    }
}
#endif
