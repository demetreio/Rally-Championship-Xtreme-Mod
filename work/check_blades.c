// Standalone geometry test for the renderer. No game installation required.
#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
typedef uint32_t DWORD;
typedef unsigned char BYTE;
typedef int BOOL;
typedef struct {float x,y,z; DWORD color;} Seed;
#define min(a,b) ((a)<(b)?(a):(b))
#include "renderer/blades.h"

int main(void){
    Seed p={11,-9,45,0xff547831};
    Seed out[BLADE_MAX+64];
    int peak=0;
    for(int dry=0;dry<=1;dry++){
        for(int mm=0;mm<=64000;mm++){
            float distance=mm/1000.f;
            Footprint slope={(signed char)(mm%175-87),(signed char)(mm%121-60),(BYTE)(mm%181),0};
            int n=blades(out,p,mm+1,distance,dry,1.f,slope);
            assert(n>=0 && n<=BLADE_MAX && n%3==0);
            if(n>peak)peak=n;
            if(mm<15000){
                int triangles=10*(dry?8:12)+(mm<8000?40:0);
                assert(n==triangles*3);
            }
            if(mm==64000)assert(n==0);
            for(int i=0;i<n;i++){
                assert(fabsf(out[i].x-p.x)<.8f);
                assert(fabsf(out[i].z-p.z)<.8f);
                assert(fabsf(out[i].y-p.y)<.8f);
                assert((out[i].color>>24)==255);
            }
        }
    }
    printf("128002 terrain and distance cases passed. Peak vertices per group %d.\n",peak);
}
