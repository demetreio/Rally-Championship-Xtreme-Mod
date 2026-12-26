// Standalone CPU checks. Pass a Data folder as cwd for the optional stress test.
#include <assert.h>
#include <windows.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
typedef struct {float x,y,z; DWORD color;} Seed;
#include "renderer/blades.h"
typedef struct {float x,y,z,width,height,angle; DWORD tint,kind;} Plant;
#include "renderer/canopy.h"

enum { N=CANOPY_SIZE, SAMPLES=N*N };
static DWORD first[SAMPLES],second[SAMPLES];

static void checkMap(const DWORD *map){
    for(int j=0;j<N;j++)for(int i=0;i<N;i++){
        DWORD c=map[j*N+i];
        unsigned r=(c>>16)&255,g=(c>>8)&255,b=c&255;
        assert((c>>24)==255 && r>=145 && r<=g && g<=b);
        if(!i || !j || i==N-1 || j==N-1)assert(c==0xffffffffu);
    }
}

static void checkShift(void){
    // A one-cell advance in X and Z leaves the unfaded interior unchanged.
    for(int j=136;j<N-136-128;j++)
        for(int i=136;i<N-136-128;i++)
            assert(first[(j+128)*N+i+128]==second[j*N+i]);
}
int main(int argc,char **argv){
    Plant tree={0,0,0,7,10,1,0,1};
    bakeCanopy(first,&tree,1,25,-128,-128,.71f,.69f,TRUE);
    bakeCanopy(second,&tree,1,25,-96,-96,.71f,.69f,TRUE);
    checkMap(first);checkShift();
    assert((first[512*N+512]&255)<210);
    assert(first[522*N+525]<first[502*N+499]);
    bakeCanopy(second,&tree,1,25,-128,-128,-.71f,-.69f,TRUE);
    assert(second[522*N+525]>second[502*N+499]);
    Plant bad[]={ {NAN,0,0,1,1,0,0,0},{0,0,0,1,INFINITY,0,0,0},
                  {0,0,0,1,2,NAN,0,0},{0,0,0,3,3,0,0,11},{0,0,0,-1,1,0,0,10} };
    bakeCanopy(first,NULL,0,5,-128,-128,.71f,.69f,TRUE);
    bakeCanopy(second,bad,5,5,-128,-128,.71f,.69f,TRUE);
    assert(!memcmp(first,second,sizeof(first)));
    Plant edge[44];
    for(int i=0;i<44;i++)edge[i]=(Plant){(i&1)?128:-128,0,(i&2)?128:-128,99,99,.9f,0,i/4};
    bakeCanopy(first,edge,44,4,-128,-128,.71f,.69f,TRUE);checkMap(first);
    puts("Soft contact, cast direction, course edges, saturation and invalid inputs passed.");
    if(argc==1)return 0;
    assert(argc==2 && !strcmp(argv[1],"--stress"));
    LARGE_INTEGER hz,start,end;
    QueryPerformanceFrequency(&hz);
    // Dense 256 m windows on snow, dry ground, woodland and both custom stages.
    int tests[][3]={{4,-384,128},{7,0,-384},{10,1152,512},{14,-640,-1664},
                    {18,1024,-640},{24,128,896},{25,256,-1024},{26,128,0}};
    for(int i=0;i<sizeof(tests)/sizeof(*tests);i++){
        int n=tests[i][0],x=tests[i][1],z=tests[i][2];
        char path[64];snprintf(path,sizeof(path),"RCX-Grass/%02d.woods",n);
        FILE *f=fopen(path,"rb");assert(f);
        DWORD count;
        assert(fread(&count,4,1,f)==1 && count && count<=150000);
        Plant *plants=malloc(sizeof(Plant)*count);
        assert(plants && fread(plants,sizeof(Plant),count,f)==count);
        fclose(f);
        QueryPerformanceCounter(&start);
        for(int k=0;k<8;k++)bakeCanopy(first,plants,count,n,x,z,.71f,.69f,TRUE);
        QueryPerformanceCounter(&end);
        bakeCanopy(second,plants,count,n,x+32,z+32,.71f,.69f,TRUE);
        printf("Stage %2d, %5lu plants, %.3f ms per bake.\n",n,count,(end.QuadPart-start.QuadPart)*125./hz.QuadPart);
        fflush(stdout);
        checkMap(first);checkShift();
        free(plants);
    }
    return 0;
}
