// A 4 x 4 atlas made once on the CPU. Per-vertex colours dye the cloth and
// skin. A border on each tile keeps filtering away from neighbouring outfits.
enum {
    JACKET_ZIP,JACKET_BAND,JACKET_TEAM,JACKET_BACK,
    FABRIC,SLEEVE,JEANS,SHOE,
    FACE,SHADES,SKIN,HAIR,
    KNIT,CAMERA,LENS,GLINT,
    CLOTH_SIDE=256,CLOTH_MIPS=4
};

static DWORD fanTexel(int material,int i,int j){
    float u=(i-31.5f)/24.f,v=(j-31.5f)/24.f,x=fabsf(u);
    float r2=u*u+v*v;
    DWORD seed=0x5ca11ef1u^(DWORD)(i*127+j*677+material*50177);
    float grain=bladeUnit(&seed)-.5f;
    float fold=.025f*sinf(j*.48f+2.4f*cosf(.16f*i))+.042f*cosf(v*9.f+3.f*u);
    float value=.94f+fold+grain*.092f;
    DWORD base=0xffffff;
    if(material<=JACKET_BACK){
        value-=.12f*x*x+.045f*v;
        if(material==JACKET_BAND && v>-.39f && v<-.05f)base=0x8894a8;
        if(material==JACKET_TEAM && fabsf(v+.28f-.33f*u)<.21f)base=0x455475;
        if(material==JACKET_BACK && v<-.58f)base=0x818994;
        if(material!=JACKET_BACK){
            if(x<.047f || (v<-.65f && x<-.5f*v-.22f))base=0x3e4555;
            if(i==32)base=0xc9d1da;
            if(v>.12f && v<.59f && fabsf(x-.93f+.6f*v)<.05f)base=0x566270;
            if(u>.3f && u<.67f && v>-.56f && v<-.36f)
                base=j%6<3?0xfff8d1:0x9399b6;
        }
        if(v>.84f)value*=.64f;
    }else if(material==SLEEVE){
        if(v<-.64f || (v>.55f && v<.72f))base=0x8795a7;
    }else if(material==JEANS){
        if(x>.89f)value*=.68f;
        value+=.12f*cosf(4*u)+.045f*sinf((i+j)*1.6f);
    }else if(material==SHOE){
        base=v>.60f?0x17181d:(v>.44f?0x988f84:0x333139);
        if(x<.52f && j%6==0 && v<.2f)base=0xa7a197;
    }else if(material==FACE || material==SHADES){
        value=.99f-.11f*x*x-.21f*max(0.f,-v)+grain*.045f;
        if(v<-.73f+.11f*u)base=0x654738;
        float eye=fabsf(x-.43f);
        if(fabsf(v+.24f+.10f*x)<.05f && eye<.26f)base=0x65463b;
        if(fabsf(v+.105f)<.048f && eye<.18f)base=eye<.075f?0x261f20:0xfff7f0;
        if(material==SHADES && ((eye<.41f && v>-.32f && v<.11f-.10f*x) ||
                                 fabsf(v+.18f)<.07f))base=v<-.17f?0x52667d:0x182338;
        if(v>.00f && v<.32f && x<.045f+v*.39f)value*=u>0?.76f:1.04f;
        if(fabsf(v-.54f+.12f*x)<.055f && x<.33f)base=0x993c37;
        if(v>.7f)value*=.94f-.1f*x;
    }else if(material==HAIR){
        value=.82f+grain*.18f+.13f*sinf(i*2.f+2.f*cosf(v));
    }else if(material==KNIT){
        value+=.07f*cosf(i*2.f);
        if(v>.41f && v<.68f)base=0x78828a;
    }else if(material==CAMERA){
        base=(v<-.60f || v>.85f)?0x454954:0x20232b;
        if(u>.44f && v<-.23f)base=0xb6c6d9;
    }else if(material==LENS){
        base=r2>.85f?0x16171a:r2>.65f?0x65636b:r2>.35f?0x18222d:0x335570;
        if(fabsf(u+.31f)<.12f && fabsf(v+.31f)<.13f)base=0xc5efff;
    }else if(material==GLINT){
        // Black contributes nothing under additive blending.
        float ray=expf(-1000.f*min(u*u,v*v))*(1.f-bladeSat(r2));
        value=bladeSat(1.7f*expf(-58.f*r2)+.32f*expf(-6.f*r2)+.37f*ray);
        base=0xe6f4ff;
    }
    return bladeColor(base,value,0);
}

static BOOL fanAtlas(IDirect3DDevice8 *r,IDirect3DTexture8 **out){
    DWORD *image=malloc(CLOTH_SIDE*CLOTH_SIDE*sizeof(DWORD));
    if(!image)return FALSE;
    for(int y=0;y<CLOTH_SIDE;y++)for(int x=0;x<CLOTH_SIDE;x++)
        image[y*CLOTH_SIDE+x]=fanTexel((y/64)*4+x/64,x%64,y%64);
    BOOL ok=SUCCEEDED(CALL(r,CreateTexture,CLOTH_SIDE,CLOTH_SIDE,CLOTH_MIPS,0,
                          D3DFMT_A8R8G8B8,D3DPOOL_MANAGED,out));
    int n=CLOTH_SIDE;
    for(int level=0;ok && level<CLOTH_MIPS;level++,n/=2){
        D3DLOCKED_RECT b;
        if(FAILED(CALL(*out,LockRect,level,&b,NULL,0))){ok=FALSE;break;}
        ok=b.pBits && b.Pitch>=n*4;
        if(ok)for(int y=0;y<n;y++)memcpy((BYTE*)b.pBits+y*b.Pitch,image+n*y,n*4);
        if(FAILED(CALL(*out,UnlockRect,level)))ok=FALSE;
        for(int y=0;y<n/2;y++)for(int x=0;x<n/2;x++){
            const DWORD *p=image+2*y*n+2*x;
            image[y*(n/2)+x]=canopyMean(p[0],p[1],p[n],p[n+1]);
        }
    }
    free(image);
    if(!ok)FREECOM(*out);
    return ok;
}
