// Race widgets are authored at fixed pixel offsets, unlike the front end.
// Each strip has four XYZ/diffuse/two-UV vertices in an identity projection.
typedef struct {
    const volatile int *paused;
    const volatile float *fade;
    const volatile DWORD *widgets;
    float centerY;
} PauseMenu;

static void pauseInit(PauseMenu *p){
    memset(p,0,sizeof(*p));
    const BYTE *exe=(const BYTE*)GetModuleHandleW(NULL);
    if((uintptr_t)exe!=0x400000)return;
    const IMAGE_NT_HEADERS *pe=(const IMAGE_NT_HEADERS*)(exe+((const IMAGE_DOS_HEADER*)exe)->e_lfanew);
    DWORD size=pe->OptionalHeader.SizeOfImage;
    // The existing pause flag also controls the dimmer. Optional race types
    // have one or two extra rows. Read only the presence of the row widgets.
    if(size>=0x26d724 && !memcmp(exe+0xa6116,"CreateRally8@4",14) &&
       !memcmp(exe+0x62700,"\xd9\x44\x24\x04\xa1\xd4\x60\x62\x00",9)){
        p->paused=(const volatile int*)(exe+0x2260d4);
        p->fade=(const volatile float*)(exe+0x2260d8);
        p->widgets=(const volatile DWORD*)(exe+0x26d6e0);
    }else if(size>=0x2537bc && !memcmp(exe+0x9569e,"CreateRally8@4",14) &&
             !memcmp(exe+0x618d0,"\xd9\x44\x24\x04\xa1\xd0\xc1\x60\x00",9)){
        p->paused=(const volatile int*)(exe+0x20c1d0);
        p->fade=(const volatile float*)(exe+0x20c1d4);
        p->widgets=(const volatile DWORD*)(exe+0x253778);
    }
}

// Inside the menu, transform the cursor hotspot exactly like the buttons.
// Beyond it, interpolate to the screen edges so the cursor remains visible
// even when pause opens with the mouse in the far corner of an ultrawide.
static float pausePointer(float x,float center,float margin,float input,float output,float scale,float size){
    float delta=x-center,mid=output*.5f;
    if(delta < -margin)return max(0.f,x*(mid-margin*scale)/(center-margin));
    if(delta > margin){
        float edge=mid+margin*scale;
        float t=(delta-margin)/(input-center-margin);
        return edge+min(1.f,t)*(output-size-edge);
    }
    return mid+delta*scale;
}

static BOOL pauseQuad(PauseMenu *p,UINT w,UINT h,UINT rw,UINT rh,const float *src,float *dst){
    if(w<640 || h<480 || !rw || !rh || (p->paused && !*p->paused))return FALSE;
    BOOL sprite=fabsf(src[2]-.001f)<.00001f;
    if(!sprite && (!p->centerY || src[2]!=.5f))return FALSE;
    float x0=src[0],x1=x0,y0=src[1],y1=y0;
    for(int i=8;i<32;i+=8){
        if(src[i+2]!=src[2])return FALSE;
        x0=min(x0,src[i]);x1=max(x1,src[i]);
        y0=max(y0,src[i+1]);y1=min(y1,src[i+1]);
    }
    float x=(x0+1)*w*.5f,y=(1-y0)*h*.5f;
    float width=(x1-x0)*w*.5f,height=(y0-y1)*h*.5f;
    // The header always precedes its child rows and text. Confirmation
    // dialogs replace the stack with a single taller panel at the same origin.
    if(sprite && fabsf(x-273)<.6f && fabsf(y-231)<.6f && fabsf(width-254)<.6f){
        if(fabsf(height-136)<.6f)p->centerY=231+136*.5f;
        else if(fabsf(height-24)<.6f){
            int extra=p->widgets?!!p->widgets[1]+!!p->widgets[3]+!!p->widgets[15]:0;
            p->centerY=231+(97+24*extra)*.5f;
        }
    }
    if(!p->centerY)return FALSE;
    BOOL pointer=sprite && fabsf(width-16)<.6f && fabsf(height-32)<.6f;
    // Exclude the full-screen fade, gauges and other unrelated draws.
    if(!pointer && (x<180 || x+width>620 || y<190 || y+height>420))return FALSE;

    float scale=min(rw/640.f,rh/480.f);
    float left=rw*.5f+(x-400)*scale,top=rh*.5f+(y-p->centerY)*scale;
    if(pointer){
        float cursor=scale*.75f;
        left=pausePointer(x,400,156,w,rw,scale,16*cursor);
        top=pausePointer(y,p->centerY,96,h,rh,scale,32*cursor);
        scale=cursor;
    }
    memcpy(dst,src,32*sizeof(float));
    for(int i=0;i<32;i+=8){
        dst[i]=(2*left+(src[i]-x0)*w*scale)/rw-1;
        dst[i+1]=1-(2*top+(y0-src[i+1])*h*scale)/rh;
    }
    return TRUE;
}

// This multiplicative quad darkens the scene, including the two areas
// outside the 4:3 HUD. Leave the normal UI viewport in place for everything else.
static BOOL pauseDimmer(const PauseMenu *p,IDirect3DDevice8 *device){
    if(!p->paused || (!*p->paused && *p->fade<=0))return FALSE;
    DWORD src,dest;
    return SUCCEEDED(CALL(device,GetRenderState,D3DRS_SRCBLEND,&src)) && src==D3DBLEND_ZERO &&
           SUCCEEDED(CALL(device,GetRenderState,D3DRS_DESTBLEND,&dest)) && dest==D3DBLEND_SRCCOLOR;
}
