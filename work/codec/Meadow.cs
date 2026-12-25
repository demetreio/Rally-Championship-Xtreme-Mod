using System;

// Bake a small stand of curved blades in texture space. The height buffer,
// shading and colour modulation all wrap, including the shadows across tile edges.
public static class Meadow
{
    public static void Apply(byte[] bgra, int w, int h, int seed, bool dry)
    {
        if (bgra == null || w <= 0 || h <= 0 || bgra.Length < checked(w * h * 4))
            throw new ArgumentException("Expected a complete packed BGRA texture.");
        if (w < 16 || h < 16) return;
        new Patch(w,h,seed,dry).Bake(bgra);
    }

    sealed class Patch
    {
        // Two samples per axis keep the bending tips visible under BC compression.
        readonly int w, h, stride, rows;
        readonly float[] height, light, tint;
        readonly bool dry;
        readonly Random rng;
        float Unit() { return (float)rng.NextDouble(); }
        static float Sat(float value) { return value < 0 ? 0 : value > 1 ? 1 : value; }
        static int Wrap(int i, int n) {
            if (i<0) i+=n;
            if (i>=n) i-=n;
            return (uint)i<(uint)n ? i : ((i%n)+n)%n;
        }
        static byte Byte(float x) { return x < 0 ? (byte)0 : x > 255 ? (byte)255 : (byte)(x+.5f); }

        public Patch(int width,int length,int seed,bool arid)
        {
            w=width; h=length; stride=w*2; rows=h*2;
            rng=new Random(seed ^ 0x5E718D1); dry=arid;
            height=new float[stride*rows]; light=new float[height.Length]; tint=new float[height.Length];
        }

        // A gust turns many neighbouring plants the same way. The smaller
        // frequency band controls holes, thicker tufts and patches of dried leaves.
        float[] Field(int step)
        {
            int nx=Math.Max(2,w/step), ny=Math.Max(2,h/step);
            float[] field=new float[w*h], grid=new float[nx*ny];
            for(int i=0;i<grid.Length;i++) grid[i]=2*Unit()-1;
            for(int y=0;y<h;y++) {
                float v=y*(float)ny/h; int j=(int)v; v-=j; v=v*v*(3-2*v);
                int top=j*nx, bottom=Wrap(j+1,ny)*nx;
                for(int x=0;x<w;x++) {
                    float u=x*(float)nx/w; int i=(int)u,k=Wrap(i+1,nx); u-=i; u=u*u*(3-2*u);
                    field[y*w+x]=((1-u)*grid[top+i]+u*grid[top+k])*(1-v)
                                 +((1-u)*grid[bottom+i]+u*grid[bottom+k])*v;
                }
            }
            return field;
        }

        // Project a tapered ribbon into a local frame. Treat each side of its
        // folded central vein as a separately lit surface. A bowed profile
        // lifts the midsection, allowing tips to disappear under taller leaves.
        void Blade(float x,float y,float a,float length,float width,float rise,float straw)
        {
            float u=(float)Math.Cos(a), v=(float)Math.Sin(a);
            float bend=(Unit()-.5f)*length*.41f;
            float bright=Unit()*25-12+straw*11;
            float fold=(v*.55f-u*.83f)*13;
            float margin=width+Math.Abs(bend);
            int x0=(int)Math.Floor(x+Math.Min(0,u*length)-margin);
            int x1=(int)(x+Math.Max(0,u*length)+margin);
            int y0=(int)Math.Floor(y+Math.Min(0,v*length)-margin);
            int y1=(int)(y+Math.Max(0,v*length)+margin);
            float alongX=u/length, alongY=v/length;
            for(int j=y0;j<=y1;j++) {
                int row=Wrap(j,rows)*stride;
                float dy=j-y;
                for(int i=x0;i<=x1;i++) {
                    float dx=i-x, t=dx*alongX+dy*alongY;
                    if(t<0 || t>=1) continue;
                    float arc=4*t*(1-t);
                    float offset=dy*u-dx*v-bend*arc;
                    float radius=width*(1.04f-.98f*t+.29f*arc);
                    if(Math.Abs(offset)>radius) continue;
                    float z=rise*(.62f*t+.55f*arc);
                    int p=row+Wrap(i,stride);
                    if(z<=height[p]) continue;
                    height[p]=z;
                    light[p]=-24+54*t+14*arc+bright+(offset>0 ? fold : -fold);
                    tint[p]=straw+.18f*t;
                }
            }
        }

        void Sow()
        {
            float[] wind=Field(48), density=Field(17);
            float angle=Unit()*6.283185f;
            int count=w*h/(dry ? 52 : 37);
            for(int n=0;n<count;n++) {
                float x=Unit()*stride, y=Unit()*rows;
                int p=Math.Min((int)y/2,h-1)*w+Math.Min((int)x/2,w-1);
                float patch=density[p];
                if(Unit()>(dry?.72f:.88f)+.41f*patch) continue;
                float yaw=angle+wind[p]*2.6f+patch*1.1f+(Unit()-.5f)*2.1f;
                float size=(.70f+.62f*Unit())*(1+.29f*patch);
                float age=(Unit()-.5f)*.38f-.25f*patch+(dry?.24f:0);
                int blades=5+rng.Next(5);
                for(int k=0;k<blades;k++) {
                    bool straw=Unit()<(dry?.12f:.037f);
                    float span=((float)k/(blades-1)-.5f)*2;
                    float a=yaw+span*1.46f+(Unit()-.5f)*.56f;
                    float length=(10+13*Unit())*size*(straw?1.26f:1);
                    float width=(1.03f+.85f*Unit())*(straw?.78f:1);
                    float rise=(4.5f+6*Unit())*size*(1-.41f*Math.Abs(span));
                    Blade(x+Unit()*5-2.5f,y+Unit()*5-2.5f,a,length,width,rise,straw?1:age);
                }
            }
        }

        float Shade(int x,int y)
        {
            int p=y*stride+x;
            float z=height[p];
            float blocker=height[Wrap(y-2,rows)*stride+Wrap(x-1,stride)]-z-1.6f;
            blocker=Math.Max(blocker,height[Wrap(y-4,rows)*stride+Wrap(x-3,stride)]-z-3.8f);
            blocker=Math.Max(blocker,height[Wrap(y-7,rows)*stride+Wrap(x-5,stride)]-z-6.5f);
            return light[p]-22*Sat(blocker*.36f);
        }

        public void Bake(byte[] pixels)
        {
            Sow();
            float[] shade=new float[w*h], straw=new float[w*h];
            double mean=0, gold=0;
            for(int y=0;y<h;y++)
            for(int x=0;x<w;x++) {
                int i=y*w+x,p=y*2*stride+x*2;
                shade[i]=(Shade(2*x,2*y)+Shade(2*x+1,2*y)+Shade(2*x,2*y+1)+Shade(2*x+1,2*y+1))*.25f;
                straw[i]=(tint[p]+tint[p+1]+tint[p+stride]+tint[p+stride+1])*.25f;
                mean+=shade[i]; gold+=straw[i];
            }
            float baseLight=(float)(mean/shade.Length), baseTint=(float)(gold/shade.Length);
            for(int i=0;i<shade.Length;i++) {
                int p=4*i;
                int b=pixels[p],g=pixels[p+1],r=pixels[p+2];
                // Cool grey road boundaries and rock faces receive no blades.
                // Ochre pasture and the reddish dust in Kenya require different gates.
                float green=g-b+.44f*(g-r);
                float mask=dry ? Sat((r-b-9)/40f)*Sat((g-b+2)/26f)
                               : Sat((green-9)/25f);
                float lum=.30f*r+.59f*g+.11f*b;
                mask*=Sat((lum-10)/51f)*Sat((250-lum)/60f);
                if(mask<=0 || pixels[p+3]==0) continue;
                float dl=(shade[i]-baseLight)*mask;
                float warm=(straw[i]-baseTint)*mask;
                pixels[p]=Byte(b+.63f*dl-7*warm);
                pixels[p+1]=Byte(g+1.01f*dl+3*warm);
                pixels[p+2]=Byte(r+1.02f*dl+19*warm);
            }
        }
    }
}
