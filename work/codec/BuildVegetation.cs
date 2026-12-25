using System;
using System.Collections.Generic;
using System.IO;
using System.Threading.Tasks;
using System.Web.Script.Serialization;

// Keep the original mip chain, including the alpha-tested tree outlines.
// Only the colour difference from the new top level travels down the pyramid.
static class BuildVegetation
{
    static int Error(byte[] p, byte[] target, int at)
    {
        int b = p[at]-target[at], g = p[at+1]-target[at+1], r = p[at+2]-target[at+2];
        return (b*b + 4*g*g + 2*r*r) * (target[at+3]+1);
    }

    static void Encode(byte[] file, int pos, byte[] old, byte[] desired, int w, int h, int type)
    {
        byte[] candidate = DxtCodec.Encode(desired,w,h,type);
        byte[] trial = DxtCodec.Decode(candidate,0,w,h,type);
        int step = type == 1 ? 8 : 16;
        int offset = 0;
        for (int y=0;y<h;y+=4)
        for (int x=0;x<w;x+=4,offset+=step) {
            long before=0,after=0;
            for (int j=0;j<4;j++) {
                int p=4*((y+j)*w+x);
                for (int i=0;i<4;i++,p+=4) {
                    if (trial[p+3]!=old[p+3] || desired[p+3]!=old[p+3])
                        throw new InvalidDataException("Coverage changed");
                    before+=Error(old,desired,p);
                    after+=Error(trial,desired,p);
                }
            }
            // BC2 has a separate eight-byte alpha plane per compressed block.
            if (after<before)
                Buffer.BlockCopy(candidate,offset+step-8,file,pos+offset+step-8,8);
        }
        byte[] result = DxtCodec.Decode(file,pos,w,h,type);
        for(int p=3;p<result.Length;p+=4)
            if(result[p]!=old[p])throw new InvalidDataException("Alpha readback mismatch");
    }

    static float[] Reduce(float[] delta,int w,int h)
    {
        float[] dst = new float[w*h];
        for(int y=0;y<h;y+=2)
        for(int x=0;x<w;x+=2) {
            int p=(y*w+x)*4, q=y*w+2*x;
            for(int c=0;c<4;c++)
                dst[q+c]=.25f*(delta[p+c]+delta[p+4+c]+delta[p+4*w+c]+delta[p+4*w+4+c]);
        }
        return dst;
    }

    static void CheckKey(string key)
    {
        if(!System.Text.RegularExpressions.Regex.IsMatch(key,@"^stage_[0-9a-f]{64}\.tex$"))
            throw new InvalidDataException(key);
    }

    internal static byte[] Transform(byte[] input,string key,string material)
    {
        CheckKey(key);
        string kind=material;
        byte[] file=(byte[])input.Clone();
        int w=BitConverter.ToInt32(file,8),h=BitConverter.ToInt32(file,12);
        int format=BitConverter.ToInt32(file,16),levels=BitConverter.ToInt32(file,20);
        if (w<32 || h<32 || w>1024 || h>1024 || levels<4 ||
            (format!=0x31545844 && format!=0x33545844))
            throw new InvalidDataException(key);
        int type=format==0x31545844?1:3;
        int pos=24, seed=Convert.ToInt32(key.Substring(6,8),16);
        float[] delta=null;
        bool ground=kind=="grass" || kind=="dry";
        for (int mip=0;mip<(ground?3:4) && w>=8 && h>=8;mip++) {
            byte[] baseline=DxtCodec.Decode(file,pos,w,h,type);
            byte[] image=(byte[])baseline.Clone();
            if (mip==0) {
                if (ground) Meadow.Apply(image,w,h,seed,kind=="dry");
                else Canopy.Apply(image,w,h,seed,kind);
                delta=new float[image.Length];
                for(int p=0;p<image.Length;p+=4) {
                    float a=baseline[p+3]/255f;
                    for(int c=0;c<3;c++)delta[p+c]=a*(image[p+c]-baseline[p+c]);
                    delta[p+3]=a;
                }
            } else {
                float fade=mip==1?.92f:mip==2?.70f:.38f;
                for(int p=0;p<image.Length;p+=4) {
                    float gain=fade/Math.Max(.23f,delta[p+3]);
                    if(image[p+3]==0)continue;
                    for(int c=0;c<3;c++)
                        image[p+c]=(byte)Math.Max(0,Math.Min(255,(int)(image[p+c]+gain*delta[p+c]+.5f)));
                }
            }
            Encode(file,pos,baseline,image,w,h,type);
            delta=Reduce(delta,w,h);
            pos+=type==1?w*h/2:w*h;
            w/=2;h/=2;
        }
        return file;
    }

    static void Build(string dir, string key, string kind)
    {
        CheckKey(key);
        byte[] input=File.ReadAllBytes(Path.Combine(dir,"source",key));
        File.WriteAllBytes(Path.Combine(dir,"dist",key),Transform(input,key,kind));
    }

    static void Main(string[] args)
    {
        string dir=Path.GetFullPath(args[0]);
        var jobs=new JavaScriptSerializer().Deserialize<Dictionary<string,string>>(
            File.ReadAllText(Path.Combine(dir,"jobs.json")));
        Parallel.ForEach(jobs,new ParallelOptions {MaxDegreeOfParallelism=6},
            j=>Build(dir,j.Key,j.Value));
        Console.WriteLine("Completed {0} vegetation materials with original alpha.",jobs.Count);
    }
}
