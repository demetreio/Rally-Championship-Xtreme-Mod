using System;
using System.IO;
using System.Collections.Generic;
using System.Web.Script.Serialization;
using System.Threading.Tasks;

// Extend the authored chain with one top level and a coherent detail pyramid.
// The engine uses both material masks and coverage in its fourth channel.
static class BuildTerrain {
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

    // Work in signed luminance differences, so the authored alpha, hue and
    // distance-dependent shading can be retained separately at each level.
    static float[] Band(byte[] src,int w,int h,string surface,int seed,bool contrast) {
        var detailed = (byte[])src.Clone();
        Terrain.Detail(detailed,w,h,surface,seed);
        float[] result = new float[w*h];
        for (int y=0;y<h;y++) {
            int row=y*w, above=Index(y-2,h,true)*w, below=Index(y+2,h,true)*w;
            for (int x=0;x<w;x++) {
                int i=row+x, p=4*i;
                float d=Luma(detailed,p)-Luma(src,p);
                if (contrast) {
                    // Modest local contrast on the artist's surface details, with
                    // a smooth cutoff on high-contrast markings and decal edges.
                    int mid=Luma(src,p);
                    int a=Luma(src,4*(row+Index(x-2,w,true)));
                    int b=Luma(src,4*(row+Index(x+2,w,true)));
                    int c=Luma(src,4*(above+x)), e=Luma(src,4*(below+x));
                    float diff=mid-.25f*(a+b+c+e);
                    float cutoff=Math.Max(0,Math.Min(1,(56-Math.Abs(diff))/32f));
                    d+=Math.Max(-4f,Math.Min(4f,.24f*diff*cutoff));
                }
                result[i]=d;
            }
        }
        return result;
    }
    // Bilinear reconstruction at texel centers, wrapping both axes.
    static void AddBand(float[] target,float[] low,int w,int h,float gain) {
        for(int y=0;y<h*2;y++) {
            int a=(y>>1)*w, b=Index((y>>1)+2*(y&1)-1,h,true)*w;
            for(int x=0;x<w*2;x++) {
                int l=x>>1, r=Index(l+2*(x&1)-1,w,true);
                target[y*w*2+x]+=gain*(9*low[a+l]+3*(low[a+r]+low[b+l])+low[b+r])/16;
            }
        }
    }
    static float[] Reduce(float[] src,int w,int h,float gain) {
        var result=new float[w*h];
        for (int y=0;y<h;y++)
        for (int x=0;x<w;x++) {
            int p=4*y*w+2*x;
            result[y*w+x]=gain*.25f*(src[p]+src[p+1]+src[p+2*w]+src[p+2*w+1]);
        }
        return result;
    }
    static void AddDetail(byte[] pixels,float[] details,int max) {
        for(int i=0;i<details.Length;i++) {
            int p=i*4;
            float value=details[i];
            // Preserve bright markings, unlit shadows and occluded texels.
            int light=Luma(pixels,p);
            float fade=Math.Min(1,Math.Min(light,255-light)/20f);
            if(pixels[p+3]==0) fade=0;
            float delta=Math.Min(max,Math.Max(-max,value*fade));
            details[i]=delta;
            int shift=(int)(delta+(delta<0?-.5f:.5f));
            for(int c=0;c<3;c++) pixels[p+c]=ByteClamp(pixels[p+c]+shift);
        }
    }

    class Report {
        public int files;
        public long[] count=new long[3], square=new long[3], sum=new long[3], affected=new long[3];
        public void Add(Report other) {
            files+=other.files;
            for(int i=0;i<3;i++) {
                count[i]+=other.count[i]; sum[i]+=other.sum[i]; square[i]+=other.square[i]; affected[i]+=other.affected[i];
            }
        }
        public void Print(string label) {
            Console.Write("{0,-8} {1,4} textures",label,files);
            for(int i=0;i<3;i++)
                Console.Write("   {0:F2} rms, {1:F2} mean, {2:F1}% changed",
                    Math.Sqrt((double)square[i]/count[i]),(double)sum[i]/count[i],100.0*affected[i]/count[i]);
            Console.WriteLine();
        }
    }
    // Compare each compressed block to the unmodified block. Keep the existing
    // block when it is a better representation of the desired detail. This avoids
    // damaging authored color ramps with a lossy second DXT encode.
    static byte[] Encode(byte[] desired,byte[] baseline,int offset,int w,int h,int type,int level,Report stats) {
        byte[] proposed=DxtCodec.Encode(desired,w,h,type);
        byte[] old=DxtCodec.Decode(baseline,offset,w,h,type);
        byte[] trial=DxtCodec.Decode(proposed,0,w,h,type);
        int size=type==1?8:16;
        for(int y=0,block=0;y<h;y+=4)
        for(int x=0;x<w;x+=4,block+=size) {
            int before=0,after=0;
            for(int j=0;j<4;j++) {
                int p=4*((y+j)*w+x);
                for(int k=0;k<4;k++,p+=4) {
                    if(trial[p+3]!=old[p+3]) throw new InvalidDataException("Coverage changed");
                    if(old[p+3]==0)continue;
                    for(int c=0;c<3;c++) {
                        int aa=desired[p+c]-old[p+c], bb=desired[p+c]-trial[p+c];
                        int weight=c==1?4:c==2?2:1;
                        before+=weight*aa*aa; after+=weight*bb*bb;
                    }
                }
            }
            if(before<=after) Buffer.BlockCopy(baseline,offset+block,proposed,block,size);
            else if(type==3) Buffer.BlockCopy(baseline,offset+block,proposed,block,8);
        }
        // Validate every final block against the pre-detail renderer input.
        byte[] final=DxtCodec.Decode(proposed,0,w,h,type);
        for(int p=0;p<final.Length;p+=4) {
            if(final[p+3]!=old[p+3]) throw new InvalidDataException("Alpha mismatch");
            if(old[p+3]==0)continue;
            int delta=Luma(final,p)-Luma(old,p);
            stats.count[level]++;
            stats.sum[level]+=delta;
            stats.square[level]+=delta*delta;
            if(delta!=0)stats.affected[level]++;
        }
        return proposed;
    }
    internal static byte[] Transform(byte[] input,string key,string material) {
        return Transform(input,key,material,new Report{files=1});
    }
    static byte[] Transform(byte[] b,string name,string material,Report stats) {
        int w=BitConverter.ToInt32(b,8),h=BitConverter.ToInt32(b,12);
        int fmt=BitConverter.ToInt32(b,16),levels=BitConverter.ToInt32(b,20);
        if(BitConverter.ToInt32(b,0)!=0x0DA7ADDE || BitConverter.ToInt32(b,4)!=1 ||
           w<32 || h<32 || w>512 || h>512 || (w&7)!=0 || (h&7)!=0 || levels<3 ||
           (fmt!=0x31545844 && fmt!=0x33545844))
            throw new InvalidDataException(name);
        int type=fmt==0x31545844?1:3, seed=Convert.ToInt32(name.Substring(6,8),16);
        int oneSize=type==1?w*h/2:w*h;
        byte[] one=DxtCodec.Decode(b,24,w,h,type);
        byte[] half=DxtCodec.Decode(b,24+oneSize,w/2,h/2,type);
        byte[] top=DoubleLevel(one,w,h,true,false,false);
        byte[] baseTop=DxtCodec.Encode(top,w*2,h*2,type);

        // Build three octaves in one coordinate system. Near mips are filtered
        // views of the same field, never newly randomized replacements.
        float[] detail=Band(top,2*w,2*h,material,seed,false);
        float[] mid=Band(one,w,h,material,seed^0x293f9123,true);
        float[] broad=Band(half,w/2,h/2,material,seed^0x4519ab07,false);
        AddBand(mid,broad,w/2,h/2,.84f);
        AddBand(detail,mid,w,h,1.18f);
        int max=material=="snow"?14:material=="ice"?16:material=="gravel"?25:21;
        AddDetail(top,detail,max);
        var down=Reduce(detail,w,h,1);
        AddDetail(one,down,max);
        AddDetail(half,Reduce(down,w/2,h/2,.85f),max);
        var topDXT=Encode(top,baseTop,0,2*w,2*h,type,0,stats);
        var oneDXT=Encode(one,b,24,w,h,type,1,stats);
        var halfDXT=Encode(half,b,24+oneSize,w/2,h/2,type,2,stats);
        int rest=24+oneSize+oneSize/4;
        if(oneDXT.Length!=oneSize || halfDXT.Length!=oneSize/4 || topDXT.Length!=4*oneSize)
            throw new InvalidDataException("DXT size mismatch");
        var output=new byte[b.Length+4*oneSize];
        using(var s=new BinaryWriter(new MemoryStream(output,true))) {
            s.Write(b,0,8); s.Write(w*2); s.Write(h*2); s.Write(fmt); s.Write(levels+1);
            s.Write(topDXT); s.Write(oneDXT); s.Write(halfDXT); s.Write(b,rest,b.Length-rest);
            if(s.BaseStream.Position!=output.Length)throw new InvalidDataException(name);
        }
        return output;
    }
    static Report BuildOne(string file,string outdir,string material) {
        var stats=new Report{files=1};
        string name=Path.GetFileName(file);
        string dest=Path.Combine(outdir,name);
        var output=Transform(File.ReadAllBytes(file),name,material,stats);
        File.WriteAllBytes(dest,output);
        if(new FileInfo(dest).Length!=output.Length)throw new InvalidDataException(dest);
        return stats;
    }
    public static void Main(string[] args) {
        if(args.Length!=3)throw new ArgumentException("Expected input directory, output directory and material map.");
        var root=Path.GetFullPath(args[0]);
        var dest=Path.GetFullPath(args[1]);
        if(String.Equals(root.TrimEnd('\\'),dest.TrimEnd('\\'),StringComparison.OrdinalIgnoreCase))
            throw new ArgumentException("Source and destination must differ.");
        var materials=new JavaScriptSerializer().Deserialize<Dictionary<string,string>>(File.ReadAllText(args[2]));
        var results=new SortedDictionary<string,Report>();
        var total=new Report();
        foreach(var pair in materials) {
            if(!System.Text.RegularExpressions.Regex.IsMatch(pair.Key,@"^stage_[0-9a-f]{64}\.tex$") ||
               !System.Text.RegularExpressions.Regex.IsMatch(pair.Value,@"^(asphalt|dirt|gravel|grass|snow|rock|sand|ice)$"))
                throw new InvalidDataException(pair.Key);
        }
        Directory.CreateDirectory(dest);
        Parallel.ForEach(materials,new ParallelOptions{MaxDegreeOfParallelism=6},pair=>{
            var report=BuildOne(Path.Combine(root,pair.Key),dest,pair.Value);
            lock(results) {
                if(!results.ContainsKey(pair.Value))results.Add(pair.Value,new Report());
                results[pair.Value].Add(report); total.Add(report);
            }
        });
        Console.WriteLine("Decoded luma difference vs. baseline at 2x, 1x, 0.5x");
        foreach(var item in results)item.Value.Print(item.Key);
        total.Print("Total");
    }
}
