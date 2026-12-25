using System;
using System.Globalization;
using System.IO;
using System.Threading.Tasks;

// Woodland floor materials. Work at two samples per axis, then transfer just
// the litter and contact shadows onto the game's authored mip levels.
static class LeafLitter
{
    const int N=1024;
    const float Tau=6.28318530718f;
    static int Pixel(int x,int y) { return (((y&(N-1))*N)+(x&(N-1)))*4; }
    static float Sat(float x) { return x<0 ? 0 : x>1 ? 1 : x; }
    static byte Byte(float x) { return (byte)(x<0 ? 0 : x>255 ? 255 : x+.5f); }

    static byte[] Expand(byte[] p,int w)
    {
        int width=2*w;
        var target=new byte[width*width*4];
        for(int y=0;y<width;y++)
        for(int x=0;x<width;x++)
        {
            int l=x/2,t=y/2,r=(l+2*(x&1)-1)&(w-1),b=(t+2*(y&1)-1)&(w-1);
            int q=(y*width+x)*4;
            for(int c=0;c<3;c++)
                target[q+c]=(byte)((9*p[(t*w+l)*4+c]+3*p[(t*w+r)*4+c]
                    +3*p[(b*w+l)*4+c]+p[(b*w+r)*4+c]+8)>>4);
            target[q+3]=255;
        }
        return target;
    }

    sealed class Floor
    {
        readonly byte[] ground, image;
        readonly float scale, cover;
        uint state;
        float Unit()
        {
            state^=state<<13;state^=state>>17;state^=state<<5;
            return (state>>8)/16777216f;
        }
        float Jitter() { return Unit()+Unit()-1; }

        public Floor(byte[] src,float metres,float amount,uint seed)
        {
            state=seed|1u; scale=N/metres; cover=amount;
            ground=Expand(src,512); image=(byte[])ground.Clone();
        }

        float Light(float x,float y)
        {
            float sum=0;
            for(int v=-6;v<=6;v+=6)
            for(int u=-6;u<=6;u+=6)
            {
                int p=Pixel((int)x+u,(int)y+v);
                sum+=(ground[p]+5*ground[p+1]+2*ground[p+2])/8f;
            }
            return .61f+.70f*Sat(sum/(9*210f));
        }

        void Shade(int p,float a)
        {
            image[p]   = Byte(image[p]*(1-.82f*a));
            image[p+1] = Byte(image[p+1]*(1-a));
            image[p+2] = Byte(image[p+2]*(1-a));
        }
        void Blend(int p,float r,float g,float b,float a)
        {
            image[p]   = Byte(image[p]+(b-image[p])*a);
            image[p+1] = Byte(image[p+1]+(g-image[p+1])*a);
            image[p+2] = Byte(image[p+2]+(r-image[p+2])*a);
        }

        // A tapered segment with a narrow illuminated edge and an offset shadow.
        void Stick(float x,float y,float dx,float dy,float width,float value,float opacity)
        {
            float len=(float)Math.Sqrt(dx*dx+dy*dy);
            if(len<.1f)return;
            float u=dx/len,v=dy/len;
            int r=(int)Math.Ceiling(width+2);
            int ix=(int)Math.Floor(x),iy=(int)Math.Floor(y);
            int endx=(int)Math.Floor(x+dx),endy=(int)Math.Floor(y+dy);
            for(int j=Math.Min(iy,endy)-r;j<=Math.Max(iy,endy)+r;j++)
            for(int i=Math.Min(ix,endx)-r;i<=Math.Max(ix,endx)+r;i++)
            {
                float t=((i-x)*u+(j-y)*v)/len;
                if(t<0 || t>1)continue;
                float d=(j-y)*u-(i-x)*v;
                float f=Sat(width*(1-.44f*t)+.64f-Math.Abs(d));
                if(f==0)continue;
                Shade(Pixel(i+1,j+1),f*.35f*opacity);
                float l=value+Math.Min(24,Math.Max(-24,17*d*(v-u)));
                Blend(Pixel(i,j),l,l*.72f,l*.42f,f*opacity);
            }
        }

        void Twigs(float metres)
        {
            int count=(int)(metres*metres*1.35f*cover);
            for(int i=0;i<count;i++)
            {
                float x=N*Unit(), y=N*Unit(), angle=Tau*Unit(), value=Light(x,y)*(66+42*Unit());
                float width=.0049f*scale*(1+Unit()),length=(.018f+.049f*Unit())*scale;
                int parts=2+(int)(4*Unit());
                for(int j=0;j<parts;j++)
                {
                    angle+=.41f*Jitter();
                    float dx=(float)Math.Cos(angle)*length, dy=(float)Math.Sin(angle)*length;
                    Stick(x,y,dx,dy,width,value,.93f);
                    if(j>0 && Unit()<.33f)
                    {
                        float branch=angle+(Unit()<.5f ? -1 : 1)*(.44f+.71f*Unit());
                        Stick(x,y,(float)Math.Cos(branch)*length,(float)Math.Sin(branch)*length,
                              width*.57f,value+12,.86f);
                    }
                    width*=.84f;
                    x+=dx; y+=dy;
                }
            }
            // Fallen conifer needles, often in pairs with a shared base.
            int needles=(int)(metres*metres*47*cover);
            for(int i=0;i<needles;i++)
            {
                float x=N*Unit(), y=N*Unit(), angle=Tau*Unit();
                float len=(.022f+Unit()*.052f)*scale;
                float value=(84+Unit()*110)*Light(x,y);
                for(int j=0;j<(i%3==0?2:1);j++)
                {
                    Stick(x,y,(float)Math.Cos(angle)*len,(float)Math.Sin(angle)*len,.56f,value,.86f);
                    angle+=.12f+.42f*Unit();
                }
            }
        }

        // A bed of smaller broken blades, bark chips and decomposed flakes.
        // Modulate the local pigment so bare clearings retain the original soil.
        void Understory()
        {
            uint oldState=state;
            state^=0x5D178321u;
            for(int i=0;i<68000;i++)
            {
                int cx=(int)(N*Unit()),cy=(int)(N*Unit());
                int center=Pixel(cx,cy);
                float live=Sat((ground[center+1]-ground[center+2]+4)/28f);
                float wind=(float)Math.Sin(cx*(Tau*6/N)+Math.Sin(cy*(Tau*4/N)));
                float angle=live*(wind+2.8f*Jitter())+(1-live)*Tau*Unit();
                float u=(float)Math.Cos(angle),v=(float)Math.Sin(angle);
                float len=(1.34f+Unit()*2.75f)*(1+live*1.14f);
                float width=(.78f+Unit()*1.7f)*(1-.52f*live);
                float value=Jitter()*32;
                float bevel=.22f+.59f*Unit(),brown=Jitter()*5;
                float gain=.73f+.44f*cover;
                int dx=(int)(Math.Abs(u)*len+Math.Abs(v)*width+1.5f);
                int dy=(int)(Math.Abs(v)*len+Math.Abs(u)*width+1.5f);
                for(int y=-dy;y<=dy;y++)
                for(int x=-dx;x<=dx;x++)
                {
                    float a=(x*u+y*v)/len, b=(y*u-x*v)/width;
                    float f=Math.Abs(a),g=Math.Abs(b);
                    float dist=Math.Max(f,g)+bevel*Math.Min(f,g);
                    if(dist>1.3f)continue;
                    float tilt=-(.55f*x+.83f*y)/len;
                    float face=Sat((1.06f-dist)*3.2f);
                    float shadow=Sat((1.3f-dist)*3)*(1-face);
                    float shift=gain*((value+tilt*24+live*a*21)*face-11*shadow);
                    int p=Pixel(cx+x,cy+y);
                    image[p]=Byte(image[p]+shift*.82f);
                    image[p+1]=Byte(image[p+1]+shift);
                    image[p+2]=Byte(image[p+2]+shift+brown*face);
                }
            }
            // Return the local mean to the source before adding the leaf layer.
            for(int p=0;p<image.Length;p+=4)
            {
                float grit=Jitter()*12+5;
                for(int c=0;c<3;c++)
                {
                    float amount=grit+image[p+c]-ground[p+c];
                    float delta=amount*31/(31+.36f*Math.Abs(amount));
                    image[p+c]=Byte(ground[p+c]+delta);
                }
            }
            state=oldState;
        }

        // Values are sRGB pigment colors under diffuse light. Nearby grass or
        // soil controls brightness, and each leaf gets a small weathering shift.
        static readonly int[] colors = {
            0x9a652e,0x96602c,0x7d4920,0x94502c,0xb36a2d,0xc78936,
            0xa97732,0xc99a44,0x8c5c28,0x775436,0x815b24,0x8f6623,
            0x703e25,0x8c3d1c,0xaa5425,0xa26b46,0x81502b,0x604124,
            0xc6a053,0xcc8d2a,0xd7b756,0x9b903c,0x797336,0x666329
        };

        void Leaf(float x,float y,float direction,float length)
        {
            float u=(float)Math.Cos(direction),v=(float)Math.Sin(direction);
            int type=(int)(Unit()*4);
            float half=length*.5f;
            float span=half*((type==1?.66f:type==2?.4f:.54f)+Jitter()*.18f);
            float skew=.22f*Jitter(),bend=.38f*Jitter(), twist=.4f*Jitter();
            float side=Unit()<.5f ? -.12f : .12f;
            float z=.62f+.85f*Unit();
            int pigment=colors[(int)(Unit()*colors.Length)];
            float brightness=Light(x,y)*(1+.25f*Jitter());
            float red=(pigment>>16)*brightness;
            float green=((pigment>>8)&255)*brightness*(1+.11f*Jitter());
            float blue=(pigment&255)*brightness;
            float rim=(.4f+Unit()*.6f);
            int radius=(int)Math.Ceiling(half*1.37f)+2;
            int ix=(int)Math.Floor(x),iy=(int)Math.Floor(y);
            float shiftX=.95f*z,shiftY=1.65f*z;
            for(int pass=0;pass<2;pass++)
            {
                bool shadow=pass==0;
                float cx=shadow?x+shiftX:x,cy=shadow?y+shiftY:y;
                if(!shadow)Stick(x-u*half*.8f,y-v*half*.8f,-u*half*.63f,-v*half*.63f,.78f,red*.76f,.88f);
                for(int j=iy-radius;j<=iy+radius;j++)
                for(int i=ix-radius;i<=ix+radius;i++)
                {
                    float t=((i-cx)*u+(j-cy)*v)/half;
                    if(t<=-1 || t>=1)continue;
                    float q=((j-cy)*u-(i-cx)*v)/span-bend*(1-t*t);
                    float abs=Math.Abs(q);
                    float curve=1-t*t;
                    float profile=type==1 ? (float)Math.Sqrt(curve)*(1-.32f*t) :
                                  type==2 ? curve : curve*(1-.34f*t);
                    // Soft beech serrations and deeper lobes on oak leaves.
                    float phase=t*3.6f+skew+(q>0?.11f:0);
                    float lobe=2*(phase-(float)Math.Floor(phase)) - 1;
                    if(type==0)profile*=1-.32f*lobe*lobe;
                    if(type==1)profile*=1-.13f*Math.Abs(lobe);
                    profile*=1+skew*q+twist*q*t;
                    float edge=(profile-abs)*span;
                    if(edge < (shadow?-1.5f:-.5f))continue;
                    int p=Pixel(i,j);
                    if(shadow) { Shade(p,.56f*Sat(.58f+edge*.35f));continue; }
                    float fold=q<0 ? side : -side;
                    float roll=(v*.54f-u*.82f)*q*.24f-(u*.54f+v*.82f)*t*.11f;
                    float vein=Sat(1.13f-abs*span)*.16f;
                    float branch=(t-abs*.38f)*3.3f;
                    vein+=Sat(1-10*Math.Abs(branch-(float)Math.Round(branch)))*.082f;
                    float fleck=.12f*Jitter();
                    float lip=Sat(1.25f-edge)*rim*(.1f+roll);
                    float light=.95f+fold+roll+vein+fleck+lip;
                    Blend(p,red*light,green*light,blue*light,Sat(edge+.53f)*.96f);
                }
            }
        }

        public float[] Run()
        {
            float metres=N/scale;
            Understory();
            Twigs(metres);
            int remaining=(int)(40*cover*metres*metres+.5f);
            while(remaining>0)
            {
                float cx=N*Unit(),cy=N*Unit();
                float direction=Tau*Unit();
                float drift=scale*(.065f+.21f*Unit());
                int group=Unit()<.63f ? 1 : 3+(int)(10*Unit());
                for(int i=0;i<group && remaining>0;i++,remaining--)
                {
                    float offset=drift*Jitter(), deflect=drift*.52f*Jitter();
                    float a=direction+3.1f*Jitter();
                    float x=cx+offset*(float)Math.Cos(direction)-deflect*(float)Math.Sin(direction);
                    float y=cy+offset*(float)Math.Sin(direction)+deflect*(float)Math.Cos(direction);
                    float length=scale*(.108f+.059f*Jitter())*(Unit()<.13f?.58f:1);
                    Leaf(x,y,a,length);
                }
            }
            float[] delta=new float[N*N];
            for(int y=0;y<N;y+=2)
            for(int x=0;x<N;x+=2)
            for(int c=0;c<3;c++)
            {
                int p=Pixel(x,y)+c, q=p+4*N;
                delta[y*N+2*x+c]=.25f*(image[p]+image[p+4]+image[q]+image[q+4]
                    -ground[p]-ground[p+4]-ground[q]-ground[q+4]);
            }
            return delta;
        }
    }

    static float[] Half(float[] d,int w)
    {
        var result=new float[w*w];
        for(int y=0;y<w;y+=2)
        for(int x=0;x<w;x+=2)
        for(int c=0;c<3;c++)
        {
            int p=(y*w+x)*4+c;
            result[y*w+2*x+c]=.25f*(d[p]+d[p+4]+d[p+w*4]+d[p+w*4+4]);
        }
        return result;
    }

    static void Encode(byte[] file,int pos,byte[] old,int w,float[] delta,bool added)
    {
        byte[] art=(byte[])old.Clone();
        float strength=w>=128 ? 1 : w==64 ? .86f : .50f;
        for(int p=0;p<art.Length;p++)
            art[p]=Byte(art[p]+strength*delta[p]);
        byte[] encoded=DxtCodec.Encode(art,w,w,1);
        byte[] actual=DxtCodec.Decode(encoded,0,w,w,1);
        int count=0;
        for(int y=0;y<w;y+=4)
        for(int x=0;x<w;x+=4,count+=8)
        {
            int before=0,after=0;
            for(int j=0;j<4;j++)
            for(int i=0;i<4;i++)
            {
                int p=((y+j)*w+x+i)*4;
                if(actual[p+3]!=255 || old[p+3]!=255)
                    throw new InvalidDataException("Unexpected cutout in forest floor");
                for(int c=0;c<3;c++)
                {
                    int a=art[p+c]-old[p+c], b=art[p+c]-actual[p+c];
                    int weight=c==1?4:c==2?2:1;
                    before+=weight*a*a;
                    after+=weight*b*b;
                }
            }
            // Keep untouched BC1 blocks verbatim, including older authored mips.
            if(added || before>after)Buffer.BlockCopy(encoded,count,file,pos+count,8);
        }
    }

    internal static byte[] Transform(byte[] input,string[] job)
    {
        string name=job[0]+".tex";
        float span=float.Parse(job[1],CultureInfo.InvariantCulture);
        float amount=float.Parse(job[2],CultureInfo.InvariantCulture);
        uint seed=uint.Parse(job[3]);
        byte[] source=input;
        int w=BitConverter.ToInt32(source,8);
        if(w!=256 && w!=512)throw new InvalidDataException(name);
        byte[] top=DxtCodec.Decode(source,24,w,w,1);
        int extra=w==256 ? 512*512/2 : 0;
        if(extra>0)top=Expand(top,w);
        byte[] file=new byte[source.Length+extra];
        Buffer.BlockCopy(source,0,file,0,24);
        Buffer.BlockCopy(source,24,file,24+extra,source.Length-24);
        Buffer.BlockCopy(BitConverter.GetBytes(512),0,file,8,4);
        Buffer.BlockCopy(BitConverter.GetBytes(512),0,file,12,4);
        Buffer.BlockCopy(BitConverter.GetBytes(10),0,file,20,4);
        float[] delta=new Floor(top,span,amount,seed).Run();
        int pos=24;
        for(int s=512;s>=32;s/=2)
        {
            byte[] baseline=s==512 ? top : DxtCodec.Decode(file,pos,s,s,1);
            Encode(file,pos,baseline,s,delta,s==512 && extra>0);
            pos+=s*s/2;
            delta=Half(delta,s);
        }
        return file;
    }

    static void Build(string dir,string[] job)
    {
        string name=job[0]+".tex";
        byte[] input=File.ReadAllBytes(Path.Combine(dir,"originals",name));
        File.WriteAllBytes(Path.Combine(dir,"rendered",name),Transform(input,job));
    }

    static void Main(string[] args)
    {
        string dir=Path.GetFullPath(args[0]);
        Directory.CreateDirectory(Path.Combine(dir,"rendered"));
        string[] jobs=File.ReadAllLines(Path.Combine(dir,"floor.tsv"));
        Parallel.ForEach(jobs,new ParallelOptions{MaxDegreeOfParallelism=6},
            j=>Build(dir,j.Split('\t')));
        Console.WriteLine("Completed {0} woodland materials",jobs.Length);
    }
}
