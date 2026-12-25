using System;
using System.IO;
using System.Globalization;
using System.Threading.Tasks;

// Each panel is one square in a continuous panoramic strip. The first and last
// samples share coordinates with the neighboring panel, including at the wrap.
static class Skyline
{
    const int Size=512;
    static int Limit(int x,int n) { return x<0 ? 0 : x>=n ? n-1 : x; }
    static byte Byte(float x) { return (byte)(x<0 ? 0 : x>=255 ? 255 : x+.5f); }
    static float Mix(float a,float b,float t) { return a+(b-a)*t; }
    static float Ramp(float x) { return x<0 ? 0 : x>1 ? 1 : x*x*(3-2*x); }
    static float Soft(float x) { return x/(1+Math.Abs(x)); }

    // Interpolate an additional mip above X8R8G8B8 originals. Clamp to the
    // source edge and limit ringing around the sun, ridges and isolated stars.
    static byte Hermite(float a,float b,float c,float d)
    {
        float s=(-9*a+111*b+29*c-3*d)/128;
        return Byte(Math.Max(Math.Min(b,c),Math.Min(Math.Max(b,c),s)));
    }
    static byte[] Expand(byte[] p)
    {
        var mid=new byte[Size*256*4];
        var dst=new byte[Size*Size*4];
        for(int i=0;i<Size;i++)
        {
            int b=i/2, step=(i&1)*2-1;
            int a=Limit(b-step,256), c=Limit(b+step,256), d=Limit(b+2*step,256);
            for(int y=0;y<256;y++)
            for(int z=0;z<4;z++)
            {
                int k=4*y*256+z;
                mid[(y*Size+i)*4+z]=Hermite(p[k+4*a],p[k+4*b],p[k+4*c],p[k+4*d]);
            }
        }
        for(int i=0;i<Size;i++)
        {
            int b=i/2, step=(i&1)*2-1, s=4*Size;
            int a=Limit(b-step,256), c=Limit(b+step,256), d=Limit(b+2*step,256);
            for(int j=0;j<s;j++)
                dst[i*s+j]=Hermite(mid[s*a+j],mid[s*b+j],mid[s*c+j],mid[s*d+j]);
        }
        return dst;
    }

    sealed class Panorama
    {
        readonly int columns,rows,tx,ty;
        readonly float horizon;
        readonly float[] noise=new float[65536];
        readonly bool night, sunset, desert, fog, snow, plateau, mist, coast, pale;

        public Panorama(string[] job)
        {
            string kind=job[1];
            horizon=float.Parse(job[2],CultureInfo.InvariantCulture);
            uint state=uint.Parse(job[3])|1u;
            columns=int.Parse(job[4]); rows=int.Parse(job[5]);
            tx=int.Parse(job[6]); ty=int.Parse(job[7]);
            night=kind=="polar" || kind=="stars" || kind=="midnight";
            sunset=kind=="sunset";
            desert=kind=="desert" || kind=="canyon";
            fog=kind=="fog"; mist=kind=="mist"; coast=kind=="coast";
            snow=kind=="snow"; plateau=kind=="savanna" || kind=="midday";
            pale=fog || mist || coast || kind=="lake";
            for(int i=0;i<noise.Length;i++)
            {
                state^=state<<13;state^=state>>17;state^=state<<5;
                noise[i]=(state>>8)/8388608f-1;
            }
        }

        float N(float u,float v,int frequency)
        {
            float x=u*frequency, y=v*frequency;
            int i=(int)Math.Floor(x), j=(int)Math.Floor(y);
            float a=Ramp(x-i), b=Ramp(y-j);
            int width=columns*frequency;
            if(i<0) i+=width; else if(i>=width) i-=width;
            int next=i+1==width ? 0 : i+1;
            j*=1711;
            return Mix(Mix(noise[(i+j)&65535],noise[(next+j)&65535],a),
                       Mix(noise[(i+j+1711)&65535],noise[(next+j+1711)&65535],a),b);
        }

        // Advect two layers of cloud at different heights. The thinner layer
        // shears horizontally. Detail in both layers narrows near the horizon.
        float Cloud(float u,float v)
        {
            float warp=N(u,v,2), shear=N(u+.21f,v+5,4);
            float x=u+.16f*v+.062f*warp+.035f*shear;
            float y=1.48f*v+.24f*v*v+.085f*warp+.028f*shear;
            float body=.51f*N(x,y,4)+.26f*N(x,y,9)+.14f*N(x,y,19)
                      +.08f*N(x,y,38)+.045f*N(x,y,77)+.025f*N(x,y,157);
            float veil=.60f*N(u+.4f*v,y*3.1f,5)+.28f*N(x,y*3.5f,11)+.12f*N(x,y*3.5f,23);
            return .81f*body+.19f*veil;
        }

        float Ridge(float x,float band)
        {
            return .076f*N(x,band,2)+.036f*N(x,band,5)+.018f*N(x,band,12)
                   +.007f*N(x,band,26)+.003f*N(x,band,55)+.002f*N(x,band,126);
        }

        // Low-frequency silhouettes emerging from coastal mist. Fade with
        // distance so the old road course stays in front of the remote hills.
        float Layers(float u,float v,float l)
        {
            if(v<horizon-.24f || v>horizon+.31f) return 0;
            float height=coast ? .60f : 1;
            float a=v-horizon+.100f+height*Ridge(u,22);
            float b=v-horizon+.025f+height*Ridge(u,33);
            float c=v-horizon-.045f+height*Ridge(u,60);
            float valley=Ramp(a*95)*(1-Ramp(a*6))*10
                        +Ramp(b*145)*(1-Ramp(b*6))*14
                        +Ramp(c*180)*(1-Ramp(c*5))*19;
            return valley*Ramp((l-55)/53)*(fog?.74f:coast?.91f:1);
        }

        float Ground(float x,float y)
        {
            float j=N(x,y,10);
            float u=x+.016f*j, v=y+.019f*j;
            if(desert) v=v*2.7f-.043f*N(u,v,4);
            if(plateau) v=v*2.1f;
            float clumps=N(u,v,30);
            float grain=N(u,v,68)+.72f*N(u,v,133)+.49f*N(u,v,252);
            return 5*j+clumps*7+grain*7;
        }

        static float LocalContrast(float[] luma,int x,int y,int radius)
        {
            int i=y*Size+x;
            int r=Math.Min(radius,Math.Min(Math.Min(x,y),Math.Min(Size-1-x,Size-1-y)));
            return luma[i]-.25f*(luma[i-r]+luma[i+r]+luma[i-r*Size]+luma[i+r*Size]);
        }

        public byte[] Render(byte[] original)
        {
            const int halo=4, side=Size+2*halo;
            float[] field=new float[side*side];
            float[] luma=new float[Size*Size];
            byte[] dst=(byte[])original.Clone();
            for(int i=0;i<luma.Length;i++)
                luma[i]=.114f*original[4*i]+.587f*original[4*i+1]+.299f*original[4*i+2];
            if(ty<horizon+.24f)
                for(int y=0;y<side;y++)
                for(int x=0;x<side;x++)
                    field[y*side+x]=Cloud(tx+(x-halo)/511f,ty+(y-halo)/511f);
            for(int y=0;y<Size;y++)
            for(int x=0;x<Size;x++)
            {
                float u=tx+x/511f, v=ty+y/511f;
                int i=y*Size+x,p=i*4;
                float l=luma[i], r=original[p+2], g=original[p+1], b=original[p];
                int j=(y+halo)*side+x+halo;
                float cloud=field[j], shade=field[j-4*side+2], back=field[j+4*side-2];
                float front=Ramp(.35f+2.38f*cloud);
                float light=Soft(6*(back-shade));
                float mass=Ramp(.52f+.93f*N(u+.14f*v,v*1.6f+9,2)+.32f*cloud);
                float cover=Mix(fog || mist ? .50f : .07f,1,mass);
                float plume=((front-.34f)*18+light*26+cloud*13)*cover;
                float local=Soft(LocalContrast(luma,x,y,2)/35)*10
                           +Soft(LocalContrast(luma,x,y,11)/50)*15;
                float sky=1-Ramp((v-horizon+.13f)/.29f);
                if(sunset) sky=1;
                if(coast || mist || fog) sky=1-Ramp((v-horizon+.02f)/.19f);
                if(!night && !sunset && !fog)
                {
                    // Occlude the sky light on dark foreground ridges.
                    float peak=Ramp((v-horizon+.35f)/.27f);
                    sky*=1-peak*(1-Ramp((l-63)/87));
                }
                float air=Ramp(v/.103f)*(1-Ramp((v-rows+.084f)/.084f));
                float dR,dG,dB;
                if(night)
                {
                    float over=Ramp((l-28)/57);
                    float moon=Ramp(1-Math.Abs(v-horizon+.17f));
                    float veil=(1-over)*sky*(1.5f+front*6*cover+moon*3+light*3*cover);
                    float lit=local*.57f+Math.Min(8,l*.32f);
                    dR=lit+veil*.57f; dG=lit+veil*.81f; dB=lit+veil*1.38f;
                }
                else
                {
                    float white=Ramp((l-212)/43);
                    float blue=Ramp((b-r-18)/64);
                    float sun=(1-white*.85f)*(plume*(pale?.76f:1)+local*.68f);
                    float billow=front*blue*cover*(1-white);
                    float red=sun+billow*24, green=sun+billow*17, cyan=sun*.89f+billow*7;
                    if(sunset) { red=sun*.77f; green=sun; cyan=sun*.72f; }
                    float texture=v>horizon-.37f ? Ground(u,v) : 0;
                    float terrain=(texture+local*1.14f)*(snow?.63f:1)*(.46f+.54f*Ramp(l/46));
                    float depth=Ramp(1-Math.Abs(v-horizon)*3.1f);
                    float haze=depth*(1-Ramp((l-85)/104));
                    if(snow && v>1) terrain*=.32f;
                    if(pale && (fog || coast)) terrain*=.41f;
                    dR=Mix(terrain+haze*3,red,sky);
                    dG=Mix(terrain+haze*6,green,sky);
                    dB=Mix(terrain*.95f+haze*10,cyan,sky);
                    if(mist || fog || coast)
                    {
                        float layers=Layers(u,v,l);
                        dR-=layers*1.12f; dG-=layers; dB-=layers*.78f;
                    }
                }
                // Attenuate only unknown transitions at top and bottom caps.
                // At verified internal joins, use shared cylindrical coordinates.
                dst[p]=Byte(b+air*dB);dst[p+1]=Byte(g+air*dG);dst[p+2]=Byte(r+air*dR);
            }
            return dst;
        }
    }

    static byte[] Decode(byte[] file,int at,int s,int type)
    {
        if(type!=0) return DxtCodec.Decode(file,at,s,s,type);
        byte[] raw=new byte[s*s*4];
        Buffer.BlockCopy(file,at,raw,0,raw.Length);
        return raw;
    }
    static float[] Half(float[] d,int s)
    {
        float[] small=new float[s*s];
        for(int y=0;y<s;y+=2)
        for(int x=0;x<s;x+=2)
        for(int c=0;c<3;c++)
        {
            int k=4*(y*s+x)+c;
            small[y*s+2*x+c]=.25f*(d[k]+d[k+4]+d[k+s*4]+d[k+4+s*4]);
        }
        return small;
    }
    internal static byte[] Transform(byte[] input,string[] job)
    {
        string name=job[0]+".tex";
        int size=BitConverter.ToInt32(input,8), fmt=BitConverter.ToInt32(input,16);
        int type=fmt<100 ? 0 : (fmt>>24)-48;
        bool enlarge=size==256;
        if((enlarge && fmt!=22) || (!enlarge && size!=Size)) throw new InvalidDataException(name);
        byte[] original=Decode(input,24,size,type);
        if(enlarge) original=Expand(original);
        byte[] changed=new Panorama(job).Render(original);
        int offset=enlarge ? 4*Size*Size : 0;
        byte[] output=new byte[input.Length+offset];
        Buffer.BlockCopy(input,0,output,0,24);
        Buffer.BlockCopy(input,24,output,24+offset,input.Length-24);
        if(enlarge)
        {
            Buffer.BlockCopy(BitConverter.GetBytes(Size),0,output,8,4);
            Buffer.BlockCopy(BitConverter.GetBytes(Size),0,output,12,4);
            Buffer.BlockCopy(BitConverter.GetBytes(10),0,output,20,4);
        }
        var delta=new float[changed.Length];
        for(int i=0;i<delta.Length;i++)delta[i]=changed[i]-original[i];
        int pos=24;
        for(int s=Size;s>=64;s/=2)
        {
            byte[] old=s==Size ? original : Decode(output,pos,s,type);
            byte[] target=(byte[])old.Clone();
            float fade=s==Size ? 1 : s==256 ? .97f : s==128 ? .81f : .45f;
            for(int i=0;i<target.Length;i++) target[i]=Byte(old[i]+fade*delta[i]);
            byte[] encoded=type==0 ? target : DxtCodec.Encode(target,s,s,type);
            Buffer.BlockCopy(encoded,0,output,pos,encoded.Length);
            if(type!=0)
            {
                byte[] read=Decode(output,pos,s,type);
                for(int i=3;i<read.Length;i+=4)
                    if(read[i]!=old[i])throw new InvalidDataException("Alpha mismatch "+name);
            }
            pos+=encoded.Length;
            delta=Half(delta,s);
        }
        return output;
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
        var jobs=File.ReadAllLines(Path.Combine(dir,"jobs.tsv"));
        Parallel.ForEach(jobs,new ParallelOptions {MaxDegreeOfParallelism=6},
            j=>Build(dir,j.Split('\t')));
        Console.WriteLine("Built {0} panorama tiles",jobs.Length);
    }
}
