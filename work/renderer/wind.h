#ifndef RCX_WIND_H
#define RCX_WIND_H
// World-space wind runs only when a terrain pass is being drawn. Neither a
// camera cut nor an F8 lighting comparison can restart the motion.
typedef struct {
    DWORD tick;
    unsigned course;
    BOOL still;
    float phase,cs,sn,strength;
} Wind;
typedef struct {float dx,dz;} Gust;

static BOOL windDesert(unsigned course){return course==17 || course==19;}
static BOOL windDry(unsigned course){
    // USA 2 and 4 are forest courses. USA 1 and 3 have Joshua trees and cacti.
    return windDesert(course) || (course>=5 && course<=8);
}

static void windFrame(Wind *wind,unsigned course,DWORD tick,BOOL paused){
    if(wind->course!=course){
        wind->course=course;
        float heading=course*2.39996323f;
        wind->cs=cosf(heading);wind->sn=sinf(heading);
        wind->strength=course<=4?.67f:windDesert(course)?1.05f:
                       course<=8?.82f:course<=12?1.12f:course>=25?.70f:.92f;
        wind->phase=0;
    }else if(!paused && !wind->still){
        DWORD dt=tick-wind->tick;
        wind->phase+=.001f*min(dt,100u);
        // Keep sub-frame precision over long sessions. The three angular
        // frequencies below all repeat after 20 pi seconds.
        if(wind->phase>=62.83185307f)wind->phase-=62.83185307f;
    }
    wind->tick=tick;
}

// Smooth periodic approximation avoids three transcendental calls per root.
static float windWave(float radians){
    float x=radians*.159154943f;
    x-=floorf(x+.5f);
    float y=8.f*x*(1.f-2.f*fabsf(x));
    return y*(.775f+.225f*fabsf(y));
}

static Gust windAt(const Wind *wind,float x,float z,float seed,float fade){
    if(!wind || wind->still || fade<=0)return (Gust){0,0};
    float s=x*wind->cs+z*wind->sn,t=z*wind->cs-x*wind->sn;
    float swell=windWave(.18f*s+.065f*t-1.6f*wind->phase);
    float gust=windWave(.59f*s-.18f*t-3.1f*wind->phase+.4f*seed);
    float ripple=windWave(.93f*s+.58f*t-5.3f*wind->phase+seed);
    float gain=wind->strength*fade;
    float forward=(.17f+.57f*swell+.29f*gust+.14f*ripple)*gain;
    float across=(.24f*gust-.13f*ripple)*gain;
    return (Gust){wind->cs*forward-wind->sn*across,wind->sn*forward+wind->cs*across};
}

// Accumulate natural patches in stage space rather than picking a new colour
// when a tuft comes into view. Preserve brightness from the baked seed.
static DWORD windGrassColor(DWORD c,const Wind *wind,float x,float z){
    if(!wind)return c;
    unsigned n=wind->course;
    float r=(float)(c>>16&255),g=(float)(c>>8&255),b=(float)(c&255);
    float patch=windWave(x*.27f+z*.13f)*windWave(x*.055f-z*.203f);
    if(windDry(n)){
        float value=.52f*r+.39f*g+.09f*b;
        float sun=windDesert(n)?1.f:.64f;
        r=value*(1.12f+.09f*sun+.09f*patch);
        g=value*(1.03f-.06f*sun+.015f*patch);
        b=value*(.57f+.06f*patch);
    }else{
        r*=1.f+.095f*patch;g*=1.f-.042f*patch;b*=1.f+.045f*patch;
    }
    return 0xff000000u|((DWORD)min(r,255.f)<<16)|((DWORD)min(g,255.f)<<8)|(DWORD)min(b,255.f);
}
#endif
