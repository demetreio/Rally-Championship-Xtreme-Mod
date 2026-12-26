// Standalone check of the actual renderer geometry, without a graphics device.
// Run from a Data folder containing RCX-Grass or from work/leaves_scratch.
#include <assert.h>
#include "renderer/rcx.c"

int main(void){
    Woodland woods={.enabled=TRUE};
    WoodVertex mesh[WOOD_MAX_ITEM+1];
    unsigned total=0,trees=0,triangles=0,types=0;
    int stages=24;
#ifdef RCX_GEORGIA
    stages=26;
#endif
    Woodland solid={.enabled=FALSE};
    for(int stage=1;stage<=stages;stage++){
        unsigned before=trees;
        openWoods(&woods,stage);
        assert(woods.count>0);
        for(DWORD i=0;i<woods.count;i++){
            Plant a=woods.items[i];
            assert(i==0 || woods.items[i-1].kind<=a.kind);
            float cs=cosf(a.angle),sn=sinf(a.angle);
            int last=a.kind==10?11:(int)a.kind;
            if(a.kind<6)trees++;
            total++;
            for(int k=(int)a.kind;k<=last;k++){
                types|=1u<<k;
                memset(mesh,0,sizeof(mesh));
                WoodVertex *v=k<9?crown(mesh,a,cs,sn):
                              k==9?boulder(mesh,a,cs,sn,i+1):timber(mesh,a,cs,sn,k==11);
                int n=(int)(v-mesh);
                assert(n==(k<9?12:k==9?120:48));
                assert(n<=WOOD_MAX_ITEM && !mesh[n].tint);
                triangles+=n/3;
                for(int j=0;j<n;j++){
                    WoodVertex p=mesh[j];
                    assert(fabsf(p.x-a.x)<a.width+.01f && fabsf(p.z-a.z)<a.width+.01f);
                    assert(fabsf(p.y-a.y)<=a.height+.01f);
                    assert((p.tint>>24)==255);
                    assert(p.u>=0 && p.u<=1 && p.v>=0 && p.v<=1);
                }
            }
        }
        // Turning off decorative objects must never hide a solid trunk.
        openWoods(&solid,stage);
        assert(solid.count>0 && solid.count==trees-before);
        for(DWORD i=0;i<solid.count;i++)assert(solid.items[i].kind<6);
        if(stage==24)assert(trees==221058);
        // Sabaduri has 18,458 native canopies and the renderer draws the rest.
        if(stage==25)assert(solid.count==18403);
        if(stage==26)assert(solid.count==6735);
    }
    closeWoods(&solid);
    closeWoods(&woods);
    assert(types==((1u<<WOOD_TYPES)-1));
    printf("%d stages, %u renderer trees, %u props, %u triangles. All 12 material batches checked.\n",
           stages,trees,total-trees,triangles);
    return 0;
}
