#ifndef RCX_BLADES_H
#define RCX_BLADES_H
#include "wind.h"
// Ten tufts, each with up to 12 blades. Two per tuft gain an articulated
// middle section close up, adding two triangles each. No per-frame allocation.
#define BLADE_MAX (10 * (12 + 2 * 2) * 3)

static float bladeUnit(DWORD *s){
    *s^=*s<<13; *s^=*s>>17; *s^=*s<<5;
    return (*s>>8)*(1.f/16777216.f);
}
static float bladeSat(float a){return a<0.f?0.f:(a>1.f?1.f:a);}

static DWORD bladeColor(DWORD c,float gain,float straw){
    float r=((c>>16)&255)*gain+straw*24.f;
    float g=((c>>8)&255)*gain+straw*11.f;
    float b=(c&255)*gain+straw*4.f;
    return 0xff000000u|((DWORD)(r>255.f?255.f:r)<<16)
                      |((DWORD)(g>255.f?255.f:g)<<8)|(DWORD)(b>255.f?255.f:b);
}

// A footprint in the stage's Y-down coordinate system. The signed gradients
// follow the ground plane. The radius is limited by the nearest safe edge.
typedef struct {signed char dx,dz; BYTE radius,reserved;} Footprint;
static int windBlades(Seed *out,Seed p,DWORD id,float distance,BOOL dry,float gain,
                      Footprint foot,const Wind *breeze){
    if(distance>=64.f)return 0;
    Seed *begin=out;
    DWORD state=(id*3266489917u)^0x4a2d9fe1u;
    // Keep headings fixed to the stage. Even a camera reversal leaves the
    // geometry in place. Separate tuft seeds keep near and far blades aligned.
    float angle=6.2831853f*bladeUnit(&state);
    float u=cosf(angle),v=sinf(angle);
    float fade=bladeSat((64.f-distance)/14.f);
    float h=(.155f+.145f*bladeUnit(&state))*fade*(dry?.81f:1.f);
    float wind=.085f+.12f*bladeUnit(&state);
    p.color=windGrassColor(p.color,breeze,p.x,p.z);
    Gust gust=windAt(breeze,p.x,p.z,angle,bladeSat((48.f-distance)/22.f));
    wind+=.27f*gust.dx;
    float warm=dry?.59f:.10f*bladeUnit(&state);
    float bend=bladeSat((8.f-distance)*.25f);
    float rootTone=.51f*gain;
    DWORD root=bladeColor(p.color,rootTone,0);

    // Thin blades within each tuft first, then merge the distant silhouettes.
    // Widen the survivors as details fall below a pixel. Every last blade and
    // tuft shrinks into the ground so no complete ring vanishes in one frame.
    float fine=bladeSat((28.f-distance)/13.f);
    float middle=bladeSat((40.f-distance)/12.f);
    float distant=bladeSat((56.f-distance)/16.f);
    float per=1.f+2.f*middle+(dry?5.f:9.f)*fine*fine;
    float tufts=4.f+6.f*distant;
    float scale=.0085f+.009f*(1.f-fine)+.011f*(1.f-middle)+.012f*(1.f-distant);
    static const float radii[10]={.026f,.083f,.091f,.074f,.102f,.046f,.095f,.057f,.104f,.081f};
    for(int k=0;k<tufts;k++){
        DWORD s=state^(0x9e3779b9u*(DWORD)(k+1));
        float radius=radii[k]*(.82f+.18f*bladeUnit(&s))*(min(180,foot.radius)/56.f);
        float x=p.x+u*radius,z=p.z+v*radius;
        float ground=p.y+radius*(u*foot.dx+v*foot.dz)*(1.f/127);
        float y=ground+.027f;
        float tall=h*(.78f+.34f*bladeUnit(&s))*bladeSat(tufts-k);
        float shade=.90f+.19f*bladeUnit(&s);
        float straw=warm+.19f*bladeUnit(&s);
        // Rotate the blade fan independently of the outward stem position.
        float skew=bladeUnit(&s)-.5f;
        float xx=u-v*skew,zz=v+u*skew;
        float n=per;
        if(fine>0.f && fine<1.f)
            n+=fine*(1.f-fine)*(bladeUnit(&s)-.5f)*2.f;
        else bladeUnit(&s);
        for(int i=0;i<n;i++){
            float spread=.004f+.014f*bladeUnit(&s);
            float ax=x+xx*spread,az=z+zz*spread;
            float weight=bladeSat(n-i);
            float width=scale*(.78f+.48f*bladeUnit(&s))*weight;
            float rise=tall*(.63f+.48f*bladeUnit(&s))*weight;
            float lean=rise*(.19f+.54f*bladeUnit(&s));
            float dx=xx*lean+wind*rise,dz=zz*lean+.27f*gust.dz*rise;
            float wx=zz*width,wz=-xx*width;
            float tone=gain*shade*(1.15f+.45f*bladeUnit(&s));
            float gold=straw+.26f*bladeUnit(&s);
            Seed a={ax+wx,y,az+wz,root}, b={ax-wx,y,az-wz,root};
            Seed tip={ax+dx,ground-rise,az+dz,bladeColor(p.color,tone,gold)};
            if(bend>0 && (i==0 || i==4)){
                float t=.55f-.29f*bend;
                float mx=ax+t*dx,mz=az+t*dz,my=y+.55f*(tip.y-y);
                DWORD mid=bladeColor(p.color,.45f*rootTone+.55f*tone,.55f*gold);
                float f=.45f+.21f*bend;
                Seed c={mx+wx*f,my,mz+wz*f,mid},e={mx-wx*f,my,mz-wz*f,mid};
                *out++=a; *out++=b; *out++=c;
                *out++=c; *out++=b; *out++=e;
                a=c; b=e;
            }
            *out++=a; *out++=b; *out++=tip;
            float q=xx;
            xx=-.7373689f*xx-.6754903f*zz;
            zz= .6754903f*q-.7373689f*zz;
        }
        float q=u;
        u=-.7373689f*u-.6754903f*v;
        v= .6754903f*q-.7373689f*v;
    }
    return (int)(out-begin);
}
// Retain the stationary geometry entry for the standalone blade test.
static int blades(Seed *out,Seed p,DWORD id,float distance,BOOL dry,float gain,Footprint foot){
    return windBlades(out,p,id,distance,dry,gain,foot,(const Wind*)0);
}
#endif
