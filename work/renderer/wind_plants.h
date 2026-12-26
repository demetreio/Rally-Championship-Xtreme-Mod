// Blend local stands into the original tint. Keep the opaque alpha of the
// collision-bearing trunks and the muted lighting on the far side of a hill.
static DWORD windPlantShade(Plant p,unsigned stage){
    if(p.kind>=9)return p.tint;
    float patch=windWave(.071f*p.x+.033f*p.z)+.46f*windWave(.13f*p.z-.116f*p.x);
    float variety=.53f*patch+.32f*windWave(2.2f*p.angle);
    float r=(float)(p.tint>>16&255),g=(float)(p.tint>>8&255),b=(float)(p.tint&255);
    if(windDry(stage)){
        float luma=.42f*r+.45f*g+.13f*b;
        BOOL desert=windDesert(stage);
        float heat=desert?.93f:stage==7?.46f:.72f;
        r=luma*(1.03f+.08f*variety);
        g=luma*(1.00f-.17f*heat-.05f*variety);
        b=luma*(.88f-.10f*heat+.08f*variety);
    }else if(stage<=4){
        r*=.91f+.058f*variety;
        g*=.96f+.040f*variety;
        b*=1.f+.044f*variety;
    }else{
        float autumn=stage>=25?.10f:stage==13 || stage==16?.06f:0;
        r*=.96f+.18f*variety+autumn;
        g*=.97f-.055f*variety-autumn;
        b*=.96f-.13f*variety-.45f*autumn;
    }
    return 0xff000000u|((DWORD)min(r,255.f)<<16)|((DWORD)min(g,255.f)<<8)|(DWORD)min(b,255.f);
}

// Split both crossed profiles at the start of the flexible crown, leaving
// all vertices along the lower trunk immobile and its collision unchanged.
static WoodVertex *windCrown(WoodVertex *v,Plant a,float cs,float sn,const Wind *wind,float dd){
    BOOL tree=a.kind<6;
    float range=tree?210.f:110.f;
    float fade=bladeSat((1.f-dd/(range*range))*2.f);
    if(!fade || wind->still)return crown(v,a,cs,sn);
    Gust gust=windAt(wind,a.x,a.z,a.angle,fade);
    float amplitude=a.height*(a.kind==5?.009f:tree?.017f:.116f);
    float dx=gust.dx*amplitude,dz=gust.dz*amplitude;
    float half=.5f*a.width;
    float foot=a.y+(tree?.036f:.12f)*a.height;
    float joint=tree?.34f:.16f;
    for(int i=0;i<2;i++){
        float x=cs*half,z=sn*half;
        float dark=i?.69f:.76f,bright=i?.96f:1.04f;
        DWORD shade=bladeColor(a.tint,dark,0);
        DWORD mid=bladeColor(a.tint,dark+joint*(bright-dark),0);
        DWORD light=bladeColor(a.tint,bright,0);
        float u=(float)i,t=1-u,y=foot-joint*a.height;
        WoodVertex l={a.x-x,y,a.z-z,mid,u,1-joint},r={a.x+x,y,a.z+z,mid,t,1-joint};
        v=woodQuad(v,(WoodVertex){a.x-x,foot,a.z-z,shade,u,1},
                     (WoodVertex){a.x+x,foot,a.z+z,shade,t,1},l,r);
        v=woodQuad(v,l,r,(WoodVertex){a.x-x+dx,foot-a.height,a.z-z+dz,light,u,0},
                         (WoodVertex){a.x+x+dx,foot-a.height,a.z+z+dz,light,t,0});
        float tmp=cs;cs=-sn;sn=tmp;half*=.92f;
    }
    return v;
}

// Trade some low shrubs for physical leaf fans. Species vary by stage and
// patch. Selection only uses persistent world coordinates and orientation.
static BOOL windSpikes(Plant p,unsigned stage){
    if(p.kind!=7 && p.kind!=8)return FALSE;
    float patch=windWave(.21f*p.x+.125f*p.z);
    float limit=windDesert(stage)?.42f:windDry(stage)?.26f:.16f;
    return fabsf(windWave(p.angle*37.4f))<limit+.12f*patch;
}
static WoodVertex *windSpikeMesh(WoodVertex *v,Plant a,const Wind *wind,float dd){
    float fade=bladeSat((170.f*170.f-dd)/(170.f*170.f*.35f));
    a.width*=fade;a.height*=fade;
    float angle=a.angle,cs=cosf(angle),sn=sinf(angle);
    BOOL desert=windDesert(wind->course),dry=windDry(wind->course);
    Gust gust=windAt(wind,a.x,a.z,angle,bladeSat((1.f-dd/(110.f*110.f))*2.f));
    DWORD seed=0x5e71f303u^(DWORD)(fabsf(angle)*200189.f);
    DWORD colour=desert?0xb39660:dry?0xcaaa63:wind->course<=4?0xbbbdba:wind->course>=25?0x9d864d:0x788844;
    float gain=((a.tint>>8)&255)/232.f;
    // Fold paired triangles along a midrib to give each leaf a bright and
    // dark face. Pointed agave, tall savanna tussocks, softer meadow rushes.
    for(int i=0;i<12;i++){
        float outer=(float)i/11,random=bladeUnit(&seed);
        float h=a.height*(.84f+.23f*random)*(1.f-.52f*outer);
        float reach=a.width*(.07f+.36f*outer)*(.82f+.36f*bladeUnit(&seed));
        float dx=gust.dx*h*(desert?.055f:.22f),dz=gust.dz*h*(desert?.055f:.22f);
        float lean=desert?.49f:dry?.31f:.27f;
        float w=a.width*(desert?.044f:dry?.024f:.031f)*(.72f+.42f*random);
        float ax=a.x+cs*.024f,az=a.z+sn*.024f;
        float x=ax+cs*lean*reach+.28f*dx,z=az+sn*lean*reach+.28f*dz;
        float y=a.y-h*(.55f+outer*(desert?.09f:.42f));
        float shoulder=.017f*a.width;
        DWORD root=bladeColor(colour,.38f*gain,0);
        float lit=gain*(.82f+.22f*random+.12f*cs);
        DWORD edge=bladeColor(colour,lit,0);
        WoodVertex base={ax,a.y+.048f,az,root,0,0};
        WoodVertex rib={x+cs*shoulder,y,z+sn*shoulder,bladeColor(colour,.72f*lit,0),0,0};
        WoodVertex left={x-sn*w,y,z+cs*w,edge,0,0};
        WoodVertex right={x+sn*w,y,z-cs*w,bladeColor(colour,1.14f*lit,0),0,0};
        WoodVertex tip={ax+cs*reach+dx,a.y-h,az+sn*reach+dz,
                        bladeColor(colour,lit*1.17f,.42f),0,0};
        *v++=base;*v++=left;*v++=rib;
        *v++=base;*v++=rib;*v++=right;
        *v++=tip;*v++=left;*v++=rib;
        *v++=tip;*v++=rib;*v++=right;
        float old=cs;
        cs=-.7373689f*cs-.6754903f*sn;
        sn=.6754903f*old-.7373689f*sn;
    }
    return v;
}
