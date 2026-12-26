// Decorative stage geometry. All transforms are in RCX world space (Y down).
// Keep resources on the device, with only the instance list changing at load.
enum { WOOD_TYPES=12, WOOD_BUFFER=24576, WOOD_MAX_ITEM=144 };
typedef struct {float x,y,z,width,height,angle; DWORD tint,kind;} Plant;
typedef struct {float x,y,z; DWORD tint;float u,v;} WoodVertex;
typedef struct {
    BOOL enabled,attempted;
    DWORD count;
    Plant *items;
    WoodVertex *vertices;
    IDirect3DTexture8 *textures[WOOD_TYPES];
} Woodland;
static BOOL beginGrass(IDirect3DDevice8 *,DWORD *,IDirect3DVertexBuffer8 **,UINT *);

static void closeWoods(Woodland *s){
    for(int k=0;k<WOOD_TYPES;k++)FREECOM(s->textures[k]);
    free(s->items);free(s->vertices);
    s->items=NULL;s->vertices=NULL;s->count=0;
}
static int woodOrder(const void *a,const void *b){
    return (int)((const Plant*)a)->kind-(int)((const Plant*)b)->kind;
}
static void openWoods(Woodland *s,int course){
    free(s->items);s->items=NULL;s->count=0;
    char name[64];snprintf(name,sizeof(name),"RCX-Grass\\%02d.woods",course);
    FILE *f=fopen(name,"rb");
    if(!f)return;
    DWORD n=0,trees=0;
    if(fread(&n,4,1,f)==1 && n>0 && n<=150000){
        Plant *a=malloc(n*sizeof(Plant));
        if(a && fread(a,sizeof(Plant),n,f)==n){
            for(DWORD i=0;i<n;i++){
                Plant p=a[i];
                if(!(fabsf(p.x)<10000 && fabsf(p.z)<10000 && fabsf(p.y)<10000 &&
                     p.width>0 && p.width<100 && p.height>0 && p.height<100 &&
                     fabsf(p.angle)<100 && p.kind<11))continue;
                // Trunks are solid on every stage. Only disable decorative
                // props, so a car can never hit an invisible tree.
                if(!s->enabled && p.kind>=6)continue;
#ifdef RCX_GEORGIA
                // Both Georgian maps contain every other canopy.
                if((course==25 || course==26) && p.kind<6 && !(i&1))continue;
#endif
                a[s->count++]=p;
                if(p.kind<6)trees++;
            }
            qsort(a,s->count,sizeof(Plant),woodOrder);
            s->items=a;
            trace("Woods: stage %d, %lu trees, %lu roadside objects",course,trees,s->count-trees);
        }else free(a);
    }
    fclose(f);
}
static BOOL woodTexture(IDirect3DDevice8 *r,FILE *f,UINT n,IDirect3DTexture8 **out){
    if(FAILED(CALL(r,CreateTexture,n,n,0,0,D3DFMT_A8R8G8B8,D3DPOOL_MANAGED,out)))return FALSE;
    for(UINT level=0;n;level++,n/=2){
        D3DLOCKED_RECT b;
        if(FAILED(CALL(*out,LockRect,level,&b,NULL,0)))return FALSE;
        BOOL ok=b.pBits && b.Pitch>=(int)n*4;
        if(ok && b.Pitch==(int)n*4)ok=fread(b.pBits,n*4,n,f)==n;
        else for(UINT y=0;y<n && ok;y++)ok=fread((BYTE*)b.pBits+y*b.Pitch,4,n,f)==n;
        if(FAILED(CALL(*out,UnlockRect,level)) || !ok)return FALSE;
    }
    return TRUE;
}
static BOOL loadWoods(Woodland *s,IDirect3DDevice8 *r){
    s->attempted=TRUE;
    FILE *f=fopen("RCX-Grass\\woods.bin","rb");
    if(!f)return FALSE;
    DWORD sig;
    BOOL ok=fread(&sig,4,1,f)==1 && sig==0x31584457;
    for(int k=0;k<WOOD_TYPES && ok;k++)
        ok=woodTexture(r,f,k<9?512:256,&s->textures[k]);
    fclose(f);
    if(ok)s->vertices=malloc(WOOD_BUFFER*sizeof(WoodVertex));
    trace("Woods: materials ready %d",s->vertices!=NULL);
    if(!s->vertices)closeWoods(s);
    return s->vertices!=NULL;
}

static WoodVertex *woodQuad(WoodVertex *v,WoodVertex a,WoodVertex b,WoodVertex c,WoodVertex d){
    v[0]=a;v[1]=b;v[2]=c;v[3]=b;v[4]=d;v[5]=c;
    return v+6;
}
static WoodVertex *crown(WoodVertex *v,Plant a,float cs,float sn){
    float half=.5f*a.width;
    float foot=a.y+(a.kind<6?.036f:.12f)*a.height;
    float top=foot-a.height;
    // The trunk pivot stays fixed. Two perpendicular profiles preserve
    // volume as a bend or a replay moves the camera past the tree.
    for(int i=0;i<2;i++){
        float x=cs*half,z=sn*half;
        DWORD shade=bladeColor(a.tint,i?.69f:.76f,0);
        DWORD light=bladeColor(a.tint,i?.96f:1.04f,0);
        float u=(float)i,t=1-u;
        v=woodQuad(v,(WoodVertex){a.x-x,foot,a.z-z,shade,u,1},
                     (WoodVertex){a.x+x,foot,a.z+z,shade,t,1},
                     (WoodVertex){a.x-x,top,a.z-z,light,u,0},
                     (WoodVertex){a.x+x,top,a.z+z,light,t,0});
        float tmp=cs;cs=-sn;sn=tmp;half*=.92f;
    }
    return v;
}
static WoodVertex *boulder(WoodVertex *v,Plant a,float cs,float sn,DWORD id){
    WoodVertex rim[9],ledge[9],cap[9];
    DWORD seed=id*917261u+41;
    for(int i=0;i<8;i++){
        float t=.78539816f*i,x=cosf(t),z=sinf(t)*.77f;
        float r=.5f*a.width*(.84f+.23f*bladeUnit(&seed));
        float dx=(x*cs-z*sn)*r,dz=(z*cs+x*sn)*r;
        float u=.5f+x*.48f,w=.5f+z*.48f;
        float lit=.85f+.14f*(x*cs-z*sn-z*cs-x*sn);
        float h=a.height*(.79f+.21f*bladeUnit(&seed));
        float taper=.38f+.27f*bladeUnit(&seed);
        rim[i]=(WoodVertex){a.x+dx,a.y+.36f*a.height,a.z+dz,bladeColor(a.tint,.4f,0),u,w};
        ledge[i]=(WoodVertex){a.x+.97f*dx,a.y-.45f*h,a.z+.97f*dz,bladeColor(a.tint,lit,0),.5f+.38f*x,.5f+.38f*z};
        cap[i]=(WoodVertex){a.x+dx*taper,a.y-h,a.z+dz*taper,bladeColor(a.tint,.46f+.58f*lit,0),.5f+.24f*x,.5f+.24f*z};
    }
    rim[8]=rim[0];ledge[8]=ledge[0];cap[8]=cap[0];
    for(int i=0;i<8;i++){
        v=woodQuad(v,rim[i],rim[i+1],ledge[i],ledge[i+1]);
        v=woodQuad(v,ledge[i],ledge[i+1],cap[i],cap[i+1]);
        *v++=cap[i];*v++=cap[i+1];
        *v++=(WoodVertex){a.x,a.y-a.height,a.z,bladeColor(a.tint,1.08f,0),.5f,.5f};
    }
    return v;
}
static WoodVertex *timber(WoodVertex *v,Plant a,float cs,float sn,BOOL ends){
    WoodVertex lo[9],hi[9];
    float r=.5f*a.height,L=.5f*a.width;
    for(int i=0;i<=8;i++){
        float t=i*.78539816f,f=cosf(t),g=sinf(t);
        float u=ends?.5f+.5f*f:0.f,w=ends?.5f+.5f*g:i*.125f;
        DWORD color=bladeColor(a.tint,ends?.84f:.76f-.32f*g,0);
        lo[i]=(WoodVertex){a.x-L*cs-r*sn*f,a.y+(g-.59f)*r,a.z-L*sn+r*cs*f,color,u,w};
        hi[i]=(WoodVertex){a.x+L*cs-r*sn*f*.84f,a.y+(.84f*g-.59f)*r,a.z+L*sn+r*cs*f*.84f,color,ends?u:1,w};
    }
    for(int i=0;i<8;i++){
        if(!ends)v=woodQuad(v,lo[i],lo[i+1],hi[i],hi[i+1]);
        else{
            *v++=lo[i];*v++=lo[i+1];
            *v++=(WoodVertex){a.x-L*cs,a.y-.59f*r,a.z-L*sn,a.tint,.5f,.5f};
            *v++=hi[i];*v++=hi[i+1];
            *v++=(WoodVertex){a.x+L*cs,a.y-.59f*r,a.z+L*sn,a.tint,.5f,.5f};
        }
    }
    return v;
}

static void drawWoods(Woodland *s,IDirect3DDevice8 *r,const D3DMATRIX *m,const D3DMATRIX *p,
                      float cx,float cy,float cz,BOOL report){
    if(!s->attempted && !loadWoods(s,r))return;
    if(!s->vertices)return;
    LARGE_INTEGER start,end,freq;
    if(report)QueryPerformanceCounter(&start);
    DWORD token=0;
    IDirect3DVertexBuffer8 *vb=NULL;
    UINT stride=0;
    if(!beginGrass(r,&token,&vb,&stride))return;
    CALL(r,SetVertexShader,D3DFVF_XYZ|D3DFVF_DIFFUSE|D3DFVF_TEX1);
    CALL(r,SetRenderState,D3DRS_ALPHATESTENABLE,TRUE);
    CALL(r,SetRenderState,D3DRS_ALPHAFUNC,D3DCMP_GREATER);
    CALL(r,SetRenderState,D3DRS_ALPHAREF,108);
    CALL(r,SetRenderState,D3DRS_WRAP0,0);
    CALL(r,SetTextureStageState,0,D3DTSS_MAXMIPLEVEL,0);
    CALL(r,SetTextureStageState,0,D3DTSS_COLOROP,D3DTOP_MODULATE);
    CALL(r,SetTextureStageState,0,D3DTSS_COLORARG1,D3DTA_TEXTURE);
    CALL(r,SetTextureStageState,0,D3DTSS_COLORARG2,D3DTA_DIFFUSE);
    CALL(r,SetTextureStageState,0,D3DTSS_ALPHAOP,D3DTOP_MODULATE);
    CALL(r,SetTextureStageState,0,D3DTSS_ALPHAARG1,D3DTA_TEXTURE);
    CALL(r,SetTextureStageState,0,D3DTSS_ALPHAARG2,D3DTA_DIFFUSE);
    CALL(r,SetTextureStageState,0,D3DTSS_TEXCOORDINDEX,0);
    CALL(r,SetTextureStageState,0,D3DTSS_TEXTURETRANSFORMFLAGS,D3DTTFF_DISABLE);
    CALL(r,SetTextureStageState,0,D3DTSS_ADDRESSU,D3DTADDRESS_CLAMP);
    CALL(r,SetTextureStageState,0,D3DTSS_ADDRESSV,D3DTADDRESS_CLAMP);
    CALL(r,SetTextureStageState,0,D3DTSS_MAGFILTER,D3DTEXF_LINEAR);
    CALL(r,SetTextureStageState,0,D3DTSS_MINFILTER,D3DTEXF_LINEAR);
    CALL(r,SetTextureStageState,0,D3DTSS_MIPFILTER,D3DTEXF_LINEAR);
    CALL(r,SetTextureStageState,0,D3DTSS_MIPMAPLODBIAS,0);
    UINT visibleTrees=0,visibleProps=0;
    UINT draws=0,triangles=0;
    HRESULT hr=S_OK;
    // Sorted runs share materials. The final pass replays just the log run
    // for the two cut ends. Clip a conservative bounding volume in view space.
    DWORD first=0,logs=s->count;
    for(DWORD kind=0;kind<WOOD_TYPES;kind++){
        if(kind==10)logs=first;
        if(kind==11)first=logs;
        WoodVertex *v=s->vertices;
        BOOL bound=FALSE;
        DWORD match=kind==11?10:kind;
        while(first<s->count && s->items[first].kind==match){
            Plant a=s->items[first++];
            float x=a.x-cx,y=a.y-cy,z=a.z-cz;
            float dd=x*x+y*y+z*z;
            float range=kind<6?550.f:170.f;
            if(dd>=range*range)continue;
            float h=a.height*.5f,rad=.6f*a.width+h;
            float depth=x*m->_13+(y-h)*m->_23+z*m->_33;
            if(depth< -rad || fabsf((x*m->_11+(y-h)*m->_21+z*m->_31)*p->_11)>depth+2*rad ||
               fabsf((x*m->_12+(y-h)*m->_22+z*m->_32)*p->_22)>depth+2*rad)continue;
            if(!bound){
                hr=CALL(r,SetTexture,0,(IDirect3DBaseTexture8*)s->textures[kind]);
                if(FAILED(hr))goto done;
                bound=TRUE;
            }
            WoodVertex *startItem=v;
            float cs=cosf(a.angle),sn=sinf(a.angle);
            if(kind<6)visibleTrees++;else if(kind!=11)visibleProps++;
            if(kind<9)v=crown(v,a,cs,sn);
            else if(kind==9)v=boulder(v,a,cs,sn,first);
            else v=timber(v,a,cs,sn,kind==11);
            // Thin the alpha-tested silhouette near the draw limit. Trunks
            // stay rooted at full height, including when a replay reverses.
            if(dd>.68f*range*range){
                DWORD alpha=(DWORD)(104.f+151.f*bladeSat((1.f-dd/(range*range))/.32f))<<24;
                for(WoodVertex *j=startItem;j<v;j++)j->tint=(j->tint&0x00ffffff)|alpha;
            }
            if(v-s->vertices>WOOD_BUFFER-WOOD_MAX_ITEM){
                UINT count=(UINT)(v-s->vertices)/3;
                hr=CALL(r,DrawPrimitiveUP,D3DPT_TRIANGLELIST,count,s->vertices,sizeof(WoodVertex));
                draws++;triangles+=count;v=s->vertices;
                if(FAILED(hr))goto done;
            }
        }
        if(v!=s->vertices){
            UINT count=(UINT)(v-s->vertices)/3;
            hr=CALL(r,DrawPrimitiveUP,D3DPT_TRIANGLELIST,count,s->vertices,sizeof(WoodVertex));
            draws++;triangles+=count;
            if(FAILED(hr))goto done;
        }
    }
done:
    CALL(r,ApplyStateBlock,token);CALL(r,DeleteStateBlock,token);
    if(vb){CALL(r,SetStreamSource,0,vb,stride);FREECOM(vb);}
    if(report){
        QueryPerformanceCounter(&end);QueryPerformanceFrequency(&freq);
        trace("Woods: %u trees %u props, %u triangles in %u draws, %.2f ms result %08lx",
              (unsigned)visibleTrees,(unsigned)visibleProps,triangles,draws,
              (double)(end.QuadPart-start.QuadPart)*1000.0/freq.QuadPart,hr);
    }
}
