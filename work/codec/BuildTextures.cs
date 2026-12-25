using System;
using System.IO;
using System.Threading.Tasks;

// Double the top level and retain the authored, prefiltered chain below it.
// The engine uses both material masks and coverage in its fourth channel.
static class BuildTextures {
    static int Index(int x,int n,bool tile) {
        return tile ? (x+n)%n : (x<0 ? 0 : x>=n ? n-1 : x);
    }
    static int Luma(byte[] a, int i) {
        return (a[i]*29 + a[i+1]*150 + a[i+2]*77 + 128) >> 8;
    }
    static byte ByteClamp(int a) { return (byte)(a<0?0:a>255?255:a); }
    static byte[] DoubleLevel(byte[] src,int w,int h,bool tile,bool mask,bool livery) {
        int stride=w*8;
        var mid=new int[h*stride];
        var output=new byte[2*h*stride];
        int[] xl=new int[2*w], xr=new int[2*w];
        for(int x=0;x<w*2;x++) {
            int i=x/2,d=(x&1)*2-1;
            int a=Index(i-d,w,tile)*4, b=i*4, c=Index(i+d,w,tile)*4, z=Index(i+2*d,w,tile)*4;
            xl[x]=b; xr[x]=c;
            for(int y=0;y<h;y++) {
                int p=y*w*4, dst=y*stride+x*4;
                for(int k=0;k<4;k++,p++)
                    mid[dst+k]=111*src[p+b]+29*src[p+c]-9*src[p+a]-3*src[p+z];
            }
        }
        for(int y=0;y<h*2;y++) {
            int j=y/2,d=(y&1)*2-1;
            int a=Index(j-d,h,tile)*stride,b=j*stride,c=Index(j+d,h,tile)*stride,z=Index(j+2*d,h,tile)*stride;
            for(int x=0;x<w*2;x++) {
                int tl=b/2+xl[x],tr=b/2+xr[x],bl=c/2+xl[x],br=c/2+xr[x];
                int edge=0,boost=0;
                if(!mask) {
                    int u=Luma(src,tl),v=Luma(src,tr),s=Luma(src,bl),t=Luma(src,br);
                    // Bias the cubic kernel toward coherent lines on diagonal decals.
                    int diag=Math.Abs(v-s)-Math.Abs(u-t);
                    if(diag>12)edge=Math.Min(96,(diag-12)*2);
                    int detail=(3*u-v-s-t);
                    boost=Math.Max(-10,Math.Min(10,detail/(livery?11:14)));
                }
                for(int k=0;k<4;k++) {
                    int p=4*x+k;
                    int val=(111*mid[b+p]+29*mid[c+p]-9*mid[a+p]-3*mid[z+p]+8192)>>14;
                    int u=src[tl+k],v=src[tr+k],s=src[bl+k],t=src[br+k];
                    if(k<3 && !mask) {
                        val+=(((3*u+t-4*val)*edge+512)>>10)+boost;
                        if(!livery && src[tl+3]>192 && Math.Min(src[tr+3],src[bl+3])<24)
                            val=(3*val+u+2)>>2;
                    }
                    // Anti-ringing limit, with no overshoot on alpha or masks.
                    int range=k==3||mask ? 0 : 4;
                    int lo=Math.Min(Math.Min(u,v),Math.Min(s,t))-range;
                    int hi=Math.Max(Math.Max(u,v),Math.Max(s,t))+range;
                    output[y*stride+p]=ByteClamp(Math.Max(lo,Math.Min(hi,val)));
                }
            }
        }
        return output;
    }
    internal static byte[] Transform(byte[] input,string key) {
        string name=key;
        var b=input;
        int w=BitConverter.ToInt32(b,8),h=BitConverter.ToInt32(b,12),fmt=BitConverter.ToInt32(b,16),levels=BitConverter.ToInt32(b,20);
        if(BitConverter.ToInt32(b,0)!=0x0DA7ADDE || BitConverter.ToInt32(b,4)!=1 || w<16 || h<16 || w>512 || h>512 || levels<1)
            throw new InvalidDataException(name);
        int type=fmt==21||fmt==22?0:((fmt>>24)-48);
        byte[] raw;
        if(type!=0)raw=DxtCodec.Decode(b,24,w,h,type);
        else {raw=new byte[w*h*4]; Buffer.BlockCopy(b,24,raw,0,raw.Length);}
        var pixels=DoubleLevel(raw,w,h,name.StartsWith("stage_"),name.StartsWith("overlay_"),name.StartsWith("finish_"));
        var top=type==0?pixels:DxtCodec.Encode(pixels,w*2,h*2,type);
        var output=new byte[24+top.Length+(levels>1 ? b.Length-24 : 0)];
        using(var s=new BinaryWriter(new MemoryStream(output,true))) {
            s.Write(b,0,8); s.Write(w*2); s.Write(h*2); s.Write(fmt); s.Write(levels==1 ? 1:levels+1);
            s.Write(top);
            if(levels>1)s.Write(b,24,b.Length-24);
        }
        return output;
    }
    static void BuildOne(string file,string dest) {
        string name=Path.GetFileName(file);
        File.WriteAllBytes(Path.Combine(dest,name),Transform(File.ReadAllBytes(file),name));
    }
    public static void Main(string[] args) {
        var files=Directory.GetFiles(args[0],"*.tex");
        Parallel.ForEach(files,new ParallelOptions{MaxDegreeOfParallelism=6},file=>BuildOne(file,args[1]));
        Console.WriteLine("Rebuilt {0} material textures",files.Length);
    }
}
