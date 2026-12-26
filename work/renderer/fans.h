// Jointed, solid geometry in a local upright frame. RCX uses Y down.
#include "crowd_materials.h"
typedef struct {float x,y,z;} FanPoint;
typedef struct {
    const FanSpot *spot;
    float cs,sn,scale,light;
    BOOL nearView;
    WoodVertex *v;
} FanPose;

static FanPoint fanPoint(float x,float y,float z){return (FanPoint){x,y,z};}
static FanPoint fanUnit(FanPoint p){
    float d=1.f/sqrtf(p.x*p.x+p.y*p.y+p.z*p.z);
    return fanPoint(p.x*d,p.y*d,p.z*d);
}
static FanPoint fanWorld(const FanPose *f,FanPoint p){
    return fanPoint(f->spot->x+(p.x*f->cs+p.z*f->sn)*f->scale,
                    f->spot->y-p.y*f->scale,
                    f->spot->z+(p.z*f->cs-p.x*f->sn)*f->scale);
}
static WoodVertex fanUV(FanPoint p,DWORD color,int tile,float u,float v){
    return (WoodVertex){p.x,p.y,p.z,color,
        (64*(tile%4)+8+48*u)/CLOTH_SIDE,(64*(tile/4)+8+48*v)/CLOTH_SIDE};
}

// Tapered cross sections follow the joint axis. The first side faces +Z.
// Below ~40 pixels tall use four sides instead of eight.
static void fanPart(FanPose *f,FanPoint a,FanPoint b,float width,float depth,
                    float taper,DWORD dye,int tile){
    static const float X[]={-.69f,.69f,1,1,.69f,-.69f,-1,-1};
    static const float Z[]={1,1,.59f,-.59f,-1,-1,-.59f,.59f};
    static const float shade[]={1,.91f,.76f,.68f,.78f,.8f,.86f,1.05f};
    FanPoint axis=fanUnit(fanPoint(b.x-a.x,b.y-a.y,b.z-a.z));
    FanPoint right=fabsf(axis.z)>.999f?fanPoint(1,0,0):fanUnit(fanPoint(axis.y,-axis.x,0));
    FanPoint front=fanPoint(right.y*axis.z,-right.x*axis.z,right.x*axis.y-right.y*axis.x);
    FanPoint lo[8],hi[8];
    int n=f->nearView?8:4;
    for(int i=0;i<n;i++){
        float x=width*(n==8?X[i]:(i==0 || i==3?-.88f:.88f));
        float z=depth*(n==8?Z[i]:(i<2?.86f:-.86f));
        float dx=x*right.x+z*front.x,dy=x*right.y+z*front.y,dz=z*front.z;
        lo[i]=fanWorld(f,fanPoint(a.x+dx,a.y+dy,a.z+dz));
        hi[i]=fanWorld(f,fanPoint(b.x+taper*dx,b.y+taper*dy,b.z+taper*dz));
    }
    for(int i=0;i<n;i++){
        int j=(i+1)%n,side=i*8/n,tex=tile;
        if(i && tile<=JACKET_TEAM)tex=side==4?JACKET_BACK:FABRIC;
        if(i && (tile==FACE || tile==SHADES))tex=side>=3 && side<=5?HAIR:SKIN;
        float gain=shade[side]*f->light;
        if(tex==HAIR && tile!=HAIR)gain*=.31f;
        DWORD dark=bladeColor(dye,gain*.85f,0),light=bladeColor(dye,gain,0);
        f->v=woodQuad(f->v,fanUV(lo[i],dark,tex,0,1),fanUV(lo[j],dark,tex,1,1),
                          fanUV(hi[i],light,tex,0,0),fanUV(hi[j],light,tex,1,0));
    }
    for(int end=0;end<2;end++){
        FanPoint *ring=end?hi:lo;
        DWORD tint=bladeColor(dye,(end?1.06f:.58f)*f->light,0);
        for(int i=2;i<n;i++){
            *f->v++=fanUV(ring[0],tint,FABRIC,.5f,.5f);
            *f->v++=fanUV(ring[i-1],tint,FABRIC,.5f,.5f);
            *f->v++=fanUV(ring[i],tint,FABRIC,.5f,.5f);
        }
    }
}

enum { FAN_MAX=2560, FAN_BUFFER=32768, FAN_RANGE=155 };
static BOOL photographer(unsigned index){return index%9==2;}
static WoodVertex *fanFigure(WoodVertex *out,const FanSpot *p,unsigned id,int stage,
                             float time,float light,BOOL close,FanPoint *flash){
    static const DWORD coats[]={0xcc3626,0x34659a,0xe9a528,0x4c585f,0x338377,0x233d68,
                               0xb33132,0xdddfd8,0x80766b,0x425396,0xf06e24,0x253039};
    static const DWORD jeans[]={0x45495a,0x59748b,0x3e4555,0x706557,0x283850};
    static const DWORD tones[]={0xffc89a,0xd78f66,0xe1a57f,0x925c45,0xf4bf96,0x754533};
    static const DWORD hair[]={0x482e1f,0x352826,0x967047,0x544d46,0x27201f};
    DWORD seed=0x6a2f9d55u^(id+1)*0x9e3779b9u;
    BOOL snow=stage<=4,warm=(stage>=5 && stage<=8) || stage==17 || stage==19;
    BOOL camera=photographer(id);
    int action=camera?0:1+(int)(bladeUnit(&seed)*5.f);
    float phase=bladeUnit(&seed)*6.28318f;
    float rhythm=phase+time*(2.3f+bladeUnit(&seed)*1.6f);
    float wave=sinf(rhythm),lean=.022f*sinf(.61f*rhythm);
    float lift=action==1 || action==4?.018f*wave:0;
    float turn=p->yaw+.09f*sinf(rhythm*.48f);
    FanPose f={p,cosf(turn),sinf(turn),.9f+.16f*bladeUnit(&seed),light,close,out};
    DWORD coat=coats[(int)(bladeUnit(&seed)*12)],trousers=jeans[(int)(bladeUnit(&seed)*5)];
    DWORD skin=tones[(int)(bladeUnit(&seed)*(stage>=5 && stage<=8?3:6))+(stage>=5 && stage<=8?3:0)];
    DWORD cap=hair[(int)(bladeUnit(&seed)*5)];
    int hat=snow?2:bladeUnit(&seed)<.38f?1:0;
    BOOL shades=warm && (id&1);
    float shoulder=1.392f+lift,waist=.902f+.4f*lift;
    BOOL longHair=(id%5==1 || id%11==4);
    if(longHair && !snow && !warm)hat=0;
    float build=.93f+.14f*bladeUnit(&seed)+(snow?.1f:0);
    if(longHair)build*=.90f;
    float stance=.115f+.085f*bladeUnit(&seed);
    for(int side=-1;side<=1;side+=2){
        float offset=side*.053f;
        FanPoint knee=fanPoint(.135f*side,.49f,offset+.034f);
        FanPoint ankle=fanPoint(stance*side,.082f,offset);
        fanPart(&f,ankle,fanPoint(knee.x,knee.y+.025f,knee.z),.075f,.083f,1.11f,trousers,JEANS);
        fanPart(&f,knee,fanPoint(side*.080f,waist+.025f,0),.087f,.093f,1.2f,trousers,JEANS);
        fanPart(&f,fanPoint(ankle.x,-.032f,offset+.058f),fanPoint(ankle.x,.125f,offset+.037f),
                .09f,.154f,.84f,0xffffff,SHOE);
    }
    fanPart(&f,fanPoint(0,waist-.027f,0),fanPoint(lean,shoulder+.038f,.04f),
            max(.192f,.204f*build),.144f,1.13f,coat,id%3);
    fanPart(&f,fanPoint(lean,shoulder+.025f,.04f),fanPoint(lean,shoulder+.104f,.045f),
            .22f*build,.145f,.57f,coat,FABRIC);
    // Hair, a turned-up collar, and a short brim break up the head silhouette.
    fanPart(&f,fanPoint(lean,shoulder+.081f,.067f),fanPoint(lean,shoulder+.161f,.067f),
            .091f,.091f,1,skin,SKIN);
    fanPart(&f,fanPoint(lean,shoulder+.127f,.086f),fanPoint(lean,shoulder+.334f,.07f),
            .083f,.097f,1.32f,skin,shades?SHADES:FACE);
    if(close){
        fanPart(&f,fanPoint(lean,shoulder+(longHair?.045f:.233f),-.006f),
                fanPoint(lean,shoulder+.32f,.026f),longHair?.144f:.101f,.081f,
                longHair?.84f:1.04f,cap,HAIR);
        for(int side=-1;side<=1;side+=2)
            fanPart(&f,fanPoint(lean+.098f*side,shoulder+(longHair?.111f:.206f),.062f),
                    fanPoint(lean+.103f*side,shoulder+.29f,.08f),
                    longHair?.027f:.016f,longHair?.060f:.033f,.94f,longHair?cap:skin,longHair?HAIR:SKIN);
    }
    DWORD hatColor=hat?(id%4?coat:0xe9dfca):cap;
    fanPart(&f,fanPoint(lean,shoulder+.302f,.062f),fanPoint(lean,shoulder+(hat?.422f:.383f),.055f),
            .117f,.133f,hat==1?.86f:.65f,hatColor,hat?KNIT:HAIR);
    if(hat==1 && close)
        fanPart(&f,fanPoint(lean,shoulder+.293f,.193f),fanPoint(lean,shoulder+.317f,.193f),
                .112f,.086f,1,coat,FABRIC);

    for(int side=-1;side<=1;side+=2){
        float s=(float)side;
        FanPoint root=fanPoint(lean+s*.206f*build,shoulder,.05f);
        FanPoint elbow=fanPoint(s*.295f,shoulder-.262f,.117f);
        FanPoint hand=fanPoint(s*.263f,shoulder-.505f,.175f+.028f*wave);
        if(camera){
            elbow=fanPoint(lean+s*.323f,shoulder-.075f,.298f);
            hand=fanPoint(lean+s*.095f,shoulder+.202f,.277f);
        }else if(action==2){
            // A short clap. The two hands touch without crossing.
            float open=.5f+.5f*cosf(rhythm*3.6f);
            elbow=fanPoint(lean+s*(.264f+.08f*open),shoulder-.18f,.22f);
            hand=fanPoint(lean+s*(.047f+.13f*open),shoulder-.015f,.37f+.035f*open);
        }else if(action==1 || (action==4 && side>0)){
            elbow=fanPoint(lean+s*.394f,shoulder+.16f+.048f*wave,.104f);
            hand=fanPoint(lean+s*(.43f+.125f*wave),elbow.y+.255f-.027f*wave*wave,.123f);
        }else if(action==3){
            elbow=fanPoint(s*.314f,shoulder-.235f,.162f);
            hand=fanPoint(s*.084f,shoulder-.283f,.279f);
        }
        // Overlap the two sleeves at a bent elbow. Bend the wrist along
        // the forearm, so clapping palms and raised fists have different poses.
        FanPoint hinge=fanPoint(elbow.x+.105f*(elbow.x-root.x),elbow.y+.105f*(elbow.y-root.y),
                                elbow.z+.105f*(elbow.z-root.z));
        fanPart(&f,root,hinge,.089f*build,.085f*build,.84f,coat,SLEEVE);
        FanPoint wrist=fanPoint(.13f*elbow.x+.87f*hand.x,.13f*elbow.y+.87f*hand.y,.13f*elbow.z+.87f*hand.z);
        fanPart(&f,elbow,wrist,.077f,.075f,.71f,warm?skin:coat,warm?SKIN:FABRIC);
        float tilt=action==2?.08f:hand.y>elbow.y?.062f:-.062f;
        fanPart(&f,fanPoint(hand.x,hand.y-.8f*tilt,hand.z-.017f),fanPoint(hand.x,hand.y+tilt,hand.z+.012f),
                .047f,.052f,.84f,snow?0x30313e:skin,SKIN);
    }
    if(camera){
        float y=shoulder+.235f;
        fanPart(&f,fanPoint(lean,y-.068f,.257f),fanPoint(lean,y+.068f,.257f),
                .117f,.072f,1,0xffffff,CAMERA);
        fanPart(&f,fanPoint(lean,y-.045f,.372f),fanPoint(lean,y+.045f,.372f),
                .055f,.093f,1,0xffffff,LENS);
        fanPart(&f,fanPoint(lean,y+.065f,.256f),fanPoint(lean,y+.134f,.256f),
                .052f,.035f,1,0x8c939b,FABRIC);
        *flash=fanWorld(&f,fanPoint(lean,y+.106f,.338f));
    }
    return f.v;
}
