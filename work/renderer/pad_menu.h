// Called just after the game's input poll on the supported 32-bit build.
// Coordinates and button state stay inside RCX, including when paused.
#ifndef RCX_PAD_MENU_H
#define RCX_PAD_MENU_H
#include <stdint.h>
#include <xinput.h>
#include "layout.h"

#ifndef RCX_FIELD
#define RCX_FIELD(type,addr) (*(volatile type *)(uintptr_t)(addr))
#endif

// Only fixed addresses vary by edition. Device pointers and offsets
// within each native 0x280-byte DirectInput record use the same format.
static DWORD padDeviceCount(void){return RCX_FIELD(DWORD,RCX_ADDR(0x6118bc,0x5faadc));}
static DWORD padDeviceBase(void){return RCX_ADDR(0x6118c0,0x5faae0);}
static DWORD padDirections(void){
    DWORD buttons=RCX_FIELD(DWORD,RCX_ADDR(0x6118b4,0x5faad4));
    return buttons==RCX_ADDR(0x61b8c0,0x604ae0) &&
           RCX_FIELD(DWORD,RCX_ADDR(0x611890,0x5faab0))==4?buttons:0;
}

// Only use the enumerated raw keyboard (type 0) or mouse (type 2).
// The controls dialog may recreate them, so never cache their pointers.
static DWORD padMenuRaw(int mouse, unsigned key){
    DWORD count=padDeviceCount();
    DWORD index=RCX_FIELD(DWORD,RCX_ADDR(0x4a8130,0x497140)+(mouse?4:0));
    if(count>64 || index>=count)return 0;
    DWORD dev=padDeviceBase()+index*0x280;
    if((RCX_FIELD(BYTE,dev)&5)!=1 || RCX_FIELD(BYTE,dev+1)!=(mouse?2:0) ||
       RCX_FIELD(WORD,dev+2)!=(mouse?20:256))return 0;
    DWORD n=RCX_FIELD(DWORD,dev+0x258);
    DWORD base=RCX_FIELD(DWORD,dev+0x27c);
    if(key>=n || n>256 || base<0x10000 || base>UINT32_MAX-n)return 0;
    return base+key;
}

// Native input writes 3 on press and 0 on release. The menu reads bits
// 0/1 and consumes bit 1. Tag our own presses so a new physical press
// immediately takes ownership, even if the player is still holding A.
static void padMenuBit(DWORD address,WORD mask,WORD down,WORD edge){
    if(!address)return;
    BYTE value=RCX_FIELD(BYTE,address);
    if(value==0x43 || value==0x41){
        if(!(down&mask))RCX_FIELD(BYTE,address)=0;
    }else if(!value && (edge&mask)){
        RCX_FIELD(BYTE,address)=0x43;
    }
}

static void padMenuMove(float x,float y,DWORD elapsed){
    static float rx,ry;
    DWORD size=RCX_ADDR(0x4b1100,0x4a01d0);
    float w=RCX_FIELD(float,size),h=RCX_FIELD(float,size+4);
    if(!(w>=1 && h>=1 && w<=16384 && h<=16384 &&
         x>=-1 && x<=1 && y>=-1 && y<=1) || x*x+y*y<.01f){
        rx=ry=0;
        return;
    }
    // Read the latest physical mouse position every tick. Retain only
    // subpixel motion, with equal speed in both axes of the 800x600 menu.
    float dt=(elapsed>50?50:elapsed)*.001f;
    rx+=x*(.25f+.75f*x*x)*w*dt;
    ry-=y*(.25f+.75f*y*y)*h*dt*(4.f/3);
    int dx=(int)rx,dy=(int)ry;
    rx-=dx;ry-=dy;
    if(!dx && !dy)return;
    DWORD cursor=RCX_ADDR(0x61b930,0x604b54);
    int px=RCX_FIELD(int,cursor),py=RCX_FIELD(int,cursor+4);
    if(px<0 || px>=w)px=(int)(w*.5f);
    if(py<0 || py>=h)py=(int)(h*.5f);
    px+=dx;py+=dy;
    RCX_FIELD(int,cursor)=px<0?0:px>=w?(int)w-1:px;
    RCX_FIELD(int,cursor+4)=py<0?0:py>=h?(int)h-1:py;
}

static BOOL padMenu(BOOL active,WORD buttons,float x,float y,BOOL paused,DWORD now){
    static WORD previous;
    static DWORD last;
    static BOOL moving;
    WORD down=active?buttons:0;
    // The pause menu takes cancel/resume through mapped actions 11/15.
    if(paused)down&=~(XINPUT_GAMEPAD_B|XINPUT_GAMEPAD_START);
    WORD edge=down&~previous;
    if(active || moving)padMenuMove(active?x:0,active?y:0,moving?now-last:16);
    last=now;moving=active;
    if(down || previous){
        padMenuBit(padMenuRaw(1,0),XINPUT_GAMEPAD_A,down,edge);
        padMenuBit(padMenuRaw(0,1),XINPUT_GAMEPAD_B,down,edge);
        padMenuBit(padMenuRaw(0,0x1c),XINPUT_GAMEPAD_START,down,edge);
        // The game's four direction bytes use the XInput D-pad bit order.
        DWORD directions=padDirections();
        if(directions)
            for(unsigned i=0;i<4;i++)padMenuBit(directions+i,(WORD)(1u<<i),down,edge);
    }
    previous=down;
    return (down&XINPUT_GAMEPAD_A)!=0;
}
#endif
