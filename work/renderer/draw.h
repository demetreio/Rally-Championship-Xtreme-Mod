static UINT needed(D3DPRIMITIVETYPE t,UINT n){
    if(t==D3DPT_TRIANGLELIST)return 3*n;
    if(t==D3DPT_TRIANGLESTRIP||t==D3DPT_TRIANGLEFAN)return n+2;
    if(t==D3DPT_LINELIST)return 2*n;
    if(t==D3DPT_LINESTRIP)return n+1;
    return n;
}
// RCX builds a separate quad for each gauge, needle and character.
// Shift the complete corner groups by equal amounts in screen space.
static void placeUI(Dev*d, char mode, UINT n, const void*data, UINT stride){
    if(!d->uiViewport||!d->anchor||d->normalVP.Width!=d->rw||d->normalVP.Height!=d->rh)return;
    int loc=0;
    if(d->world>65 && mode=='U' && n==2 && data && stride==32){
        const float *a=(const float*)data;
        float xmin=a[0],xmax=xmin,ymin=a[1],ymax=ymin;
        for(unsigned i=1;i<4;i++){
            float x=a[8*i],y=a[8*i+1];
            xmin=min(xmin,x);xmax=max(xmax,x);
            ymin=min(ymin,y);ymax=max(ymax,y);
        }
        float x=.5f*(xmin+xmax),y=.5f*(ymin+ymax);
        if(y>.66f && x<-.30f)loc=-1;
        if((y>.65f&&x>.37f)||(y<-.33f&&x>.31f))loc=1;
        if(debug&&d->frame%500==0&&d->frame<100000&&d->ui<55)
            trace("HUD %lu %.3f,%.3f %.3f,%.3f -> %d",d->frame,xmin,ymin,xmax,ymax,loc);
    }
    if(loc==d->placement)return;
    D3DVIEWPORT8 vp=d->normalVP;
    vp.Width=d->rh*4/3;vp.X=(d->rw-vp.Width)*(loc+1)/2;
    if(SUCCEEDED(CALL(d->real,SetViewport,&vp)))d->placement=loc;
}
static BOOL uiDraw(Dev*d, char mode, UINT n, const void*data, UINT stride){
    DWORD fvf=0;
    ++d->calls;
    if(debug||!d->flat)CALL(d->real,GetVertexShader,&fvf);
    d->currentFVF=fvf;
    BOOL flat=(fvf&0xe)==D3DFVF_XYZRHW;
    if(flat||d->flat)++d->ui;else ++d->world;
    BOOL correct=d->world>65 || d->classicMenu;
    uiViewport(d,d->flat&&!flat&&correct && mode!='P');
    if(d->uiViewport)placeUI(d,mode,n,data,stride);
    if(debug && (d->draws<30 || (d->frame>=50&&d->frameTrace<100) || (d->frame%500==32&&d->frame<60000&&d->calls<=5))){
        float *a=(float*)data;
        trace("F%lu %c %lu n%u fvf%lx stride%u %.1f,%.1f,%.3f,%.3f main%d",d->frame,mode,d->calls,n,fvf,stride,a?a[0]:0,a?a[1]:0,a?a[2]:0,a?a[3]:0,d->main);
        ++d->draws;if(d->frame>=50)++d->frameTrace;
    }
    return flat&&d->main&&!d->flat&&correct;
}
static const void *adjust(Dev*d,const void *src,UINT count,UINT stride){
    if(!src||!count||count>100000||stride<16||stride>128||!d->w||!d->h)return src;
    size_t bytes=count*stride;
    if(d->size<bytes){
        BYTE *tmp=realloc(d->scratch,bytes);if(!tmp)return src;
        d->scratch=tmp;d->size=bytes;
    }
    memcpy(d->scratch,src,bytes);
    float sourceWidth=(float)d->w,sourceHeight=(float)d->h;
    float sx=d->rh*4.0f/(3*sourceWidth),sy=d->rh/sourceHeight;
    float pad=(d->rw-sourceWidth*sx)*.5f;
    for(UINT i=0;i<count;++i){
        float *v=(float*)(d->scratch+i*stride);
        v[0]=(v[0]+.5f)*sx+pad-.5f;
        v[1]=(v[1]+.5f)*sy-.5f;
    }
    return d->scratch;
}
// RCX follows its textured lens sprites with one solid additive quad.
// Only this glare pass covers the scene. The next uiDraw restores the HUD.
static BOOL sunGlare(Dev *d){
    DWORD dest,src,enabled,op;
    return d->world>65 &&
           SUCCEEDED(CALL(d->real,GetRenderState,D3DRS_DESTBLEND,&dest)) && dest==D3DBLEND_ONE &&
           SUCCEEDED(CALL(d->real,GetRenderState,D3DRS_SRCBLEND,&src)) && src==D3DBLEND_SRCALPHA &&
           SUCCEEDED(CALL(d->real,GetRenderState,D3DRS_ALPHABLENDENABLE,&enabled)) && enabled &&
           SUCCEEDED(CALL(d->real,GetTextureStageState,0,D3DTSS_COLOROP,&op)) && op==D3DTOP_DISABLE;
}
static HRESULT WINAPI dev_DrawPrimitiveUP(IDirect3DDevice8 *self,D3DPRIMITIVETYPE t,UINT n,const void *data,UINT stride){
    Dev*d=(Dev*)self;
    float pause[32];
    BOOL panel=d->main && d->flat && t==D3DPT_TRIANGLESTRIP && n==2 && data && stride==32 &&
        pauseQuad(&d->pause,d->w,d->h,d->rw,d->rh,data,pause);
    if(panel)data=pause;
    if(uiDraw(d,panel?'P':'U',n,data,stride))data=adjust(d,data,needed(t,n),stride);
    // The unbatched path exposes the oversized strip directly.
    const float *v=data;
    if(d->uiViewport && t==D3DPT_TRIANGLESTRIP && n==2 && stride==32 && v &&
       v[0]==-2.f && v[1]==2.f && v[2]==.5f && v[24]==2.f && v[25]==-2.f && sunGlare(d))
        uiViewport(d,FALSE);
    return CALL(d->real,DrawPrimitiveUP,t,n,data,stride);
}
static HRESULT WINAPI dev_DrawIndexedPrimitiveUP(IDirect3DDevice8 *self,D3DPRIMITIVETYPE t,UINT first,UINT count,UINT n,const void *idx,D3DFORMAT fmt,const void *data,UINT stride){
    Dev*d=(Dev*)self;
    if(uiDraw(d,'I',n,data,stride))data=adjust(d,data,first+count,stride);
    return CALL(d->real,DrawIndexedPrimitiveUP,t,first,count,n,idx,fmt,data,stride);
}
static HRESULT WINAPI dev_DrawPrimitive(IDirect3DDevice8 *self,D3DPRIMITIVETYPE t,UINT start,UINT n){
    Dev*d=(Dev*)self;
    uiDraw(d,'V',n,NULL,0);
    return CALL(d->real,DrawPrimitive,t,start,n);
}
static HRESULT WINAPI dev_DrawIndexedPrimitive(IDirect3DDevice8 *self,D3DPRIMITIVETYPE t,UINT first,UINT count,UINT start,UINT n){
    Dev*d=(Dev*)self;
    uiDraw(d,'B',n,NULL,0);
    if(d->uiViewport && t==D3DPT_TRIANGLELIST && n==2 && count==4 &&
       (pauseDimmer(&d->pause,d->real) || sunGlare(d)))
        uiViewport(d,FALSE);
    BOOL world=d->verge && d->main && !d->flat;
    BOOL firstTerrain=world && prepareVerge(d);
    LightState old={0};
    if(world && d->lighting && (firstTerrain || sameTerrain(d)))
        beginLight(d->real,&d->verge->light,&old);
    HRESULT hr=CALL(d->real,DrawIndexedPrimitive,t,first,count,start,n);
    if(firstTerrain && SUCCEEDED(hr))drawVerge(d);
    if(old.air)d->hazeDraws++;
    if(old.slot)d->shadowDraws++;
    if(old.air || old.slot)endLight(d->real,&old);
    return hr;
}
