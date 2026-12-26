// Some of the original shrubs are shared with wet stages. Match the exact
// RGB/alpha blocks from their RCX and HD materials, and only on dry stages
// bind a warm copy. Source textures and their alpha silhouettes stay intact.
static BOOL windScrubKey(DWORD hash,BOOL desert){
    switch(hash){
        // USA 1/3: shrub, turf, the two shared hedges and a leafy tree.
        case 0x2e307980u: case 0x9c7ad8f4u:
        case 0x8c680d33u: case 0x876332dau:
        case 0x0e7123bfu: case 0x3d70dc79u:
        case 0xfcb2205eu: case 0x3ce6222eu:
        case 0x0c5a9297u: case 0x0f3afc46u:
            return desert;
        // Kenya: mix a little straw into the river-valley foliage.
        case 0x2bfd9153u: case 0x1d22a63fu:
        case 0xc10adf85u: case 0xb5090520u:
            return !desert;
    }
    return FALSE;
}
static WORD windEndpoint(WORD c,BOOL desert){
    int r=((c>>11)&31)*2,g=(c>>5)&63,b=(c&31)*2;
    if(g<=b || r>g+8)return c; // neutral rocks and already brown stems
    int luma=(r*3+g*6+b+5)/10;
    if(desert){
        r=min(62,(luma*119+50)/100);
        g=(luma*98+50)/100;
        b=(b+luma+1)/2;
    }else{
        r=(r+2*luma+1)/3;g=(g+luma+1)/2;
    }
    return (WORD)((r/2)<<11|g<<5|b/2);
}
static BOOL windScrubMatch(IDirect3DTexture8 *t,UINT n,BOOL desert){
    D3DLOCKED_RECT b;
    if(FAILED(CALL(t,LockRect,0,&b,NULL,D3DLOCK_READONLY)))return FALSE;
    DWORD h=2166136261u^n^(n<<16)^D3DFMT_DXT3;
    BOOL ok=b.pBits && b.Pitch>=(int)n*4;
    if(ok)for(UINT i=1;i<=3;i++){
        const BYTE *p=(BYTE*)b.pBits+(n*i/16)*b.Pitch+n*2;
        for(int j=0;j<32;j++)h=(h^p[j])*16777619u;
    }
    return SUCCEEDED(CALL(t,UnlockRect,0)) && ok && windScrubKey(h,desert);
}
static BOOL windScrubMip(IDirect3DTexture8 *src,IDirect3DTexture8 *dst,UINT level,UINT n,BOOL desert){
    D3DLOCKED_RECT a,b;
    if(FAILED(CALL(src,LockRect,level,&a,NULL,D3DLOCK_READONLY)))return FALSE;
    BOOL ok=SUCCEEDED(CALL(dst,LockRect,level,&b,NULL,0));
    if(ok){
        int blocks=(n+3)/4;
        ok=a.pBits && b.pBits && a.Pitch>=blocks*16 && b.Pitch>=blocks*16;
        for(int y=0;ok && y<blocks;y++){
            BYTE *row=(BYTE*)b.pBits+y*b.Pitch;
            memcpy(row,(BYTE*)a.pBits+y*a.Pitch,blocks*16);
            for(int i=0;i<blocks;i++){
                // BC2 always has four colours. The alpha nibbles and the
                // two-bit texel indices are copied without recompression.
                WORD *colors=(WORD*)(row+16*i+8);
                colors[0]=windEndpoint(colors[0],desert);
                colors[1]=windEndpoint(colors[1],desert);
            }
        }
        if(FAILED(CALL(dst,UnlockRect,level)))ok=FALSE;
    }
    return SUCCEEDED(CALL(src,UnlockRect,level)) && ok;
}
static IDirect3DBaseTexture8 *windScrubTexture(IDirect3DDevice8 *r,IDirect3DBaseTexture8 *base,unsigned stage){
    BOOL desert=windDesert(stage);
    if(!(desert || stage==7) || !base || CALL(base,GetType)!=D3DRTYPE_TEXTURE)return base;
    // A transition can briefly bind the next stage's texture while the
    // previous terrain is active. Cache misses separately for each climate.
    static const GUID lookup[2]={
        {0xc6e24975,0x33f1,0x499a,{0x90,0xa0,0x7d,0x81,0xdd,0x4d,0x8b,0x1b}},
        {0xc6e24976,0x33f1,0x499a,{0x90,0xa0,0x7d,0x81,0xdd,0x4d,0x8b,0x1b}},
    };
    static const GUID owner={0x13ba1cd6,0xcac7,0x4f4f,{0xa0,0xd4,0x2e,0x1a,0x3e,0x69,0x60,0x9a}};
    IDirect3DBaseTexture8 *cached=NULL;
    DWORD size=sizeof(cached);
    if(SUCCEEDED(CALL(base,GetPrivateData,&lookup[desert],&cached,&size)))return cached?cached:base;
    IDirect3DTexture8 *t=(IDirect3DTexture8*)base,*alt=NULL;
    D3DSURFACE_DESC s;
    if(SUCCEEDED(CALL(t,GetLevelDesc,0,&s)) && s.Width==s.Height && s.Format==D3DFMT_DXT3 &&
       (s.Width==512 || s.Width==256 || s.Width==128 || s.Width==64) && s.Pool==D3DPOOL_MANAGED &&
       windScrubMatch(t,s.Width,desert)){
        UINT levels=CALL(t,GetLevelCount);
        if(SUCCEEDED(CALL(r,CreateTexture,s.Width,s.Height,levels,0,s.Format,D3DPOOL_MANAGED,&alt))){
            BOOL ok=TRUE;
            for(UINT i=0;ok && i<levels;i++)ok=windScrubMip(t,alt,i,s.Width>>i,desert);
            if(ok && SUCCEEDED(CALL(base,SetPrivateData,&owner,alt,sizeof(IUnknown*),D3DSPD_IUNKNOWN)))
                cached=(IDirect3DBaseTexture8*)alt;
            CALL(alt,Release);
        }
    }
    if(FAILED(CALL(base,SetPrivateData,&lookup[desert],&cached,sizeof(cached),0))){
        if(cached)CALL(base,FreePrivateData,&owner);
        return base;
    }
    return cached?cached:base;
}
