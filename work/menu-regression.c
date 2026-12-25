#include <windows.h>
#include <stdio.h>
#include <assert.h>
typedef struct { DWORD X, Y, Width, Height; float MinZ, MaxZ; } D3DVIEWPORT8;
static BOOL fitMenuRect(D3DVIEWPORT8 *v, UINT rw, UINT rh, BOOL panels){
    if(!rw || !rh || !v->Width || !v->Height || rw*3<=rh*4)return FALSE;
    if(v->X>=rw || v->Y>=rh || v->Width>rw-v->X || v->Height>rh-v->Y)return FALSE;
    if(!panels && (v->Width!=rw || v->Height!=rh))return FALSE;
    UINT frame=rh*4/3, pad=(rw-frame)/2;
    UINT left=MulDiv(v->X,frame,rw), right=MulDiv(v->X+v->Width,frame,rw);
    v->X=pad+min(frame-1,left);
    v->Width=right>left ? right-left : 1;
    return TRUE;
}
int main(void){
  FILE *fp=fopen("work/renderer_before_menu/before.tsv","r");
  if(!fp)fp=fopen("work/menu-panels.tsv","r");
  assert(fp);
  char line[2048]; unsigned count=0;
  while (fgets(line,sizeof(line),fp)){
    unsigned flat,done,x,y,w,h;
    if(sscanf(line,"%*u %*u %*s %*u %*u %*u %u %u %u %u %u %u",&flat,&done,&x,&y,&w,&h)!=6||!flat||done)continue;
    if(w==3440&&h==1440)continue;
    for(int k=0;k<2;k++){
      unsigned rw=k?3840:3440,rh=k?2160:1440,pad=k?480:760;
      D3DVIEWPORT8 panel={MulDiv(x,rw,3440),MulDiv(y,rh,1440),MulDiv(w,rw,3440),MulDiv(h,rh,1440)};
      D3DVIEWPORT8 copy=panel, frame={0,0,rw,rh};
      assert(!fitMenuRect(&copy,rw,rh,FALSE));
      assert(copy.X==panel.X && copy.Width==panel.Width);
      assert(fitMenuRect(&frame,rw,rh,TRUE));
      assert(frame.X==pad && frame.Width==rw-2*pad);
      assert(fitMenuRect(&panel,rw,rh,TRUE));
      assert(panel.X>=pad && panel.X+panel.Width<=rw-pad && panel.Width>0);
      assert(panel.Y==copy.Y && panel.Height==copy.Height);
    }
    count++;
  }
  assert(count>0);
  printf("Passed %u original UI panel draws at 3440x1440 and %u simulated at 3840x2160. Gameplay subviews unchanged.\n",count,count);
  return 0;
}
