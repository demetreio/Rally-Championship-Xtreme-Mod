using System;
using System.Collections.Generic;
using System.IO;
using System.Threading.Tasks;
using System.Web.Script.Serialization;

// Bake road detail in physical scale from the UV density of the driving line.
// The stage supplies the colour, worn tracks, paint, stains and larger variations.
static class RoadSurface
{
    public class Job {
        public string kind {get;set;}
        public float scale {get;set;}
        public int metres {get;set;}
        public bool large {get;set;}
    }

    static int Wrap(int i,int n) { return i<0 ? i+n : i>=n ? i-n : i; }
    static float Sat(float a) { return a<0?0:a>1?1:a; }
    static float Mix(float a,float b,float t) { return a+t*(b-a); }
    static byte Byte(float x) { return x<0 ? (byte)0 : x>255 ? (byte)255 : (byte)(x+.5f); }
    static float Y(byte[] c,int i) { return (c[i]*29+c[i+1]*150+c[i+2]*77)*(1f/256); }

    // Sample the original texel centres, clamping at the seams. DXT3's alpha
    // often controls unrelated materials, so keep its exact quantised values.
    static byte[] Double(byte[] src,int w,int h)
    {
        var dst=new byte[src.Length*4];
        for(int y=0;y<2*h;y++)
        for(int x=0;x<2*w;x++) {
            int i=x/2,j=y/2,k=Math.Min(w-1,Math.Max(0,i+2*(x&1)-1));
            int l=Math.Min(h-1,Math.Max(0,j+2*(y&1)-1));
            int a=(j*w+i)*4,b=(j*w+k)*4,c=(l*w+i)*4,d=(l*w+k)*4;
            int p=(y*2*w+x)*4;
            for(int t=0;t<3;t++)
                dst[p+t]=(byte)((9*src[a+t]+3*(src[b+t]+src[c+t])+src[d+t]+8)/16);
            dst[p+3]=src[a+3];
        }
        return dst;
    }

    sealed class Surface
    {
        readonly int w,h,n;
        readonly bool asphalt,dirt,snow;
        readonly float ppm;
        readonly float[] body,colour,bed,ridge,patina,wear;
        readonly Random random;
        float U() { return (float)random.NextDouble(); }
        float Signed() { return U()*2-1; }

        public Surface(int width,int height,int seed,Job job)
        {
            w=width; h=height; n=w*h;
            random=new Random(seed);
            asphalt=job.kind=="asphalt";
            dirt=job.kind=="dirt";
            snow=job.kind=="snow"||job.kind=="ice";
            ppm=Math.Max(15,Math.Min(120,job.scale*(job.large?2:1)));
            body=new float[n]; colour=new float[n]; ridge=new float[n];
            // Weathering collects in patchy depressions. A second finer band
            // distributes exposed gravel irregularly across the worn surface.
            patina=Field(.59f*ppm+4);
            wear=Field(.17f*ppm+3);
            bed=Field(.05f*ppm+1.5f);
        }

        float[] Field(float size)
        {
            int nx=Math.Max(2,(int)(w/size+.5f)),ny=Math.Max(2,(int)(h/size+.5f));
            float[] grid=new float[nx*ny],result=new float[n];
            for(int i=0;i<grid.Length;i++) grid[i]=Signed();
            for(int y=0;y<h;y++) {
                float v=y*(float)ny/h; int j=(int)v; v-=j; v=v*v*(3-2*v);
                int a=j*nx,b=Wrap(j+1,ny)*nx;
                for(int x=0;x<w;x++) {
                    float u=x*(float)nx/w; int i=(int)u,k=Wrap(i+1,nx); u-=i; u=u*u*(3-2*u);
                    result[y*w+x]=Mix(Mix(grid[a+i],grid[a+k],u),Mix(grid[b+i],grid[b+k],u),v);
                }
            }
            return result;
        }

        // A stone is an uneven, bevelled flake in a randomly oriented local
        // frame. Its sloping face, contact shadow and mineral tint are related.
        void Aggregate(float radius,float coverage,float amplitude)
        {
            int number=(int)(coverage*n/(radius*radius));
            for(int k=0;k<number;k++) {
                int x=random.Next(w),y=random.Next(h),at=y*w+x;
                float damp=wear[at]*.56f+patina[at]*.44f;
                if(U()>.88f+.31f*damp) continue;
                float a=U()*6.2831853f,u=(float)Math.Cos(a),v=(float)Math.Sin(a);
                float r=radius*(.68f+.82f*U()),s=Math.Max(.54f,r*(.48f+.48f*U()));
                float ex=Signed()*.5f,ey=Signed()*.5f;
                float face=Signed()*.86f+.09f;
                float tint=Signed()*(dirt?5:asphalt?3:8);
                float power=amplitude*(.63f+.54f*U())*(1+.29f*damp);
                float a1=.23f+.45f*U(),a2=.17f+.46f*U(),tilt=Signed()*.52f;
                int extent=(int)(1.48f*r+1.5f);
                for(int j=-extent;j<=extent;j++) {
                    int row=Wrap(y+j,h)*w;
                    for(int i=-extent;i<=extent;i++) {
                        float dx=i-ex,dy=j-ey;
                        float l=(dx*u+dy*v)/r,m=(dy*u-dx*v)/s;
                        float p=Math.Abs(l+.13f*m),q=Math.Abs(m);
                        float dist=Math.Max(p+a1*q,q+a2*p)+.09f*(l-m);
                        if(dist>=1.38f) continue;
                        int idx=row+Wrap(x+i,w);
                        float cover=Sat((1.09f-dist)*Math.Min(4.5f,1.58f*r));
                        float contact=Sat((1.36f-dist)*3.1f)*(1-cover);
                        float surface=Sat(1-dist*dist);
                        body[idx]=Mix(body[idx],power*(face+tilt*l+.17f*m),cover)
                                 -power*.43f*contact;
                        colour[idx]=Mix(colour[idx],tint,cover);
                        ridge[idx]=Mix(ridge[idx],surface*power,cover);
                    }
                }
            }
        }

        // Short branching fractures. Vary their size, orientation and width
        // so the pattern still works across a flipped UV island.
        void Fissure(float x,float y,float a,int steps,float depth,bool split)
        {
            float drift=Signed()*.08f;
            for(int s=0;s<steps;s++) {
                float f=(s+.5f)/steps;
                float pressure=depth*Sat(6*(1-f))*(.66f+.48f*U());
                if(split) pressure*=Sat(5*f);
                if(split && s==steps/2)
                    Fissure(x,y,a+(U()<.5f?-1:1)*(.49f+.8f*U()),steps/3,.69f*depth,false);
                int ix=(int)x,iy=(int)y;
                for(int j=-2;j<=2;j++)
                for(int i=-2;i<=2;i++) {
                    float dx=ix+i-x,dy=iy+j-y,r=dx*dx+dy*dy;
                    if(r>4) continue;
                    int p=Wrap(iy+j,h)*w+Wrap(ix+i,w);
                    body[p]+=pressure*(.09f*Sat(1.7f-.48f*r)-Sat(1.14f-r*1.21f));
                }
                if((s&3)==0)drift=Signed()*.16f;
                a+=Signed()*.34f+drift;
                x+=(float)Math.Cos(a); y+=(float)Math.Sin(a);
                if(x<0)x+=w; if(x>=w)x-=w;
                if(y<0)y+=h; if(y>=h)y-=h;
            }
        }

        public float[] Detail(byte[] surface)
        {
            // Coherent fine aggregate, exposed chips and occasional loose clasts.
            float stone=asphalt?.017f:dirt?.032f:.043f;
            float radius=Math.Max(1.6f,ppm*stone);
            if(!snow) {
                Aggregate(1.04f,.47f,asphalt?22:24);
                Aggregate(radius,.26f,asphalt?25:dirt?27:36);
                Aggregate(radius*1.77f,asphalt?.031f:dirt?.063f:.092f,asphalt?24:dirt?32:47);
                if(asphalt||dirt) {
                    float length=Math.Max(16,.49f*ppm);
                    int cracks=(int)(n/(length*380));
                    for(int i=0;i<cracks;i++)
                        Fissure(U()*w,U()*h,U()*6.2831853f,(int)(length*(.55f+U())),asphalt?29:19,true);
                }
            } else {
                Aggregate(1.14f,.34f,11);
                Aggregate(2.15f,.09f,10);
            }
            var delta=new float[4*n];
            double mean=0,thermal=0;
            for(int y=0;y<h;y++)
            for(int x=0;x<w;x++) {
                int i=y*w+x,p=4*i;
                int l=y*w+Wrap(x-1,w),r=y*w+Wrap(x+1,w);
                int t=Wrap(y-1,h)*w+x,b=Wrap(y+1,h)*w+x;
                float bevel=.34f*(ridge[r]-ridge[l])+.48f*(ridge[b]-ridge[t]);
                int edge=Math.Min(Math.Min(x,w-1-x),Math.Min(y,h-1-y));
                float moistureFade=Sat(edge/Math.Max(6f,.23f*ppm));
                float moisten=(patina[i]+.37f*wear[i])*moistureFade;
                float speck=Signed()*(snow?6:asphalt?13:10);
                float light=body[i]+bevel+speck+bed[i]*(snow?6:10)
                          +wear[i]*moistureFade*(snow?4:8)+moisten*(snow?3:asphalt?6:8);
                float warm=colour[i]+(snow?1.8f:asphalt?3:5)*moisten;
                delta[p]=light; delta[p+1]=warm;
                mean+=light; thermal+=warm;
            }
            float avg=(float)(mean/n),tint=(float)(thermal/n);
            for(int y=0;y<h;y++)
            for(int x=0;x<w;x++) {
                int i=y*w+x,p=4*i;
                float lum=Y(surface,p);
                float mask=Sat((lum-8)/42f)*Sat((253-lum)/(snow?19f:44f));
                if(!snow) {
                    // Softly reduce the old oversized pixel noise, leaving
                    // recognisable wheel ruts and the original colour gradients.
                    float local=.25f*(Y(surface,4*(i-1+(x==0?w:0)))+Y(surface,4*(i+1-(x==w-1?w:0)))+
                                        Y(surface,4*(x+Wrap(y-1,h)*w))+Y(surface,4*(x+Wrap(y+1,h)*w)));
                    float roughness=lum-local;
                    delta[p]-=.42f*roughness*Sat((68-Math.Abs(roughness))/30f);
                }
                float l=(delta[p]-avg)*mask;
                float c=(delta[p+1]-tint)*mask;
                float limit=snow?24:asphalt?43:53;
                float d=Math.Max(-limit,Math.Min(limit,l));
                delta[p]=d-.86f*c;
                delta[p+1]=d;
                delta[p+2]=d+.7f*c;
            }
            return delta;
        }
    }

    static float[] Reduce(float[] delta,int w,int h)
    {
        var dst=new float[w*h];
        for(int y=0;y<h;y+=2)
        for(int x=0;x<w;x+=2) {
            int p=4*(y*w+x), q=y*w+2*x;
            for(int c=0;c<3;c++)
                dst[q+c]=.25f*(delta[p+c]+delta[p+4+c]+delta[p+4*w+c]+delta[p+4*w+4+c]);
        }
        return dst;
    }

    static bool Painted(byte[] src,int p)
    {
        int b=src[p],g=src[p+1],r=src[p+2];
        return (r>202 && g>198 && b>180) || (r>166 && g>115 && r-b>72 && g-b>42);
    }

    static int Error(byte[] a,byte[] b,int p)
    {
        int db=a[p]-b[p],dg=a[p+1]-b[p+1],dr=a[p+2]-b[p+2];
        return db*db+4*dg*dg+2*dr*dr;
    }

    static void Encode(byte[] dst,int pos,byte[] src,int w,int h,int type,
                       float[] delta,float gain,bool paint,bool added)
    {
        var target=(byte[])src.Clone();
        int stride=type==1?8:16;
        for(int p=0;p<src.Length;p+=4) {
            if(type==1 && src[p+3]==0) continue;
            for(int c=0;c<3;c++) target[p+c]=Byte(src[p+c]+gain*delta[p+c]);
        }
        byte[] choice=DxtCodec.Encode(target,w,h,type);
        byte[] trial=DxtCodec.Decode(choice,0,w,h,type);
        int off=0;
        for(int y=0;y<h;y+=4)
        for(int x=0;x<w;x+=4,off+=stride) {
            int before=0,after=0;
            bool protect=!added && (x==0 || y==0 || x+4==w || y+4==h);
            for(int j=0;j<4;j++) {
                int p=4*((y+j)*w+x);
                for(int i=0;i<4;i++,p+=4) {
                    if(trial[p+3]!=src[p+3]) throw new InvalidDataException("Coverage changed");
                    if(paint && Painted(src,p)) protect=true;
                    before+=Error(src,target,p);
                    after+=Error(trial,target,p);
                }
            }
            // Preserve marked blocks, untouched seams and all alpha bytes.
            if(!protect && (added || after<before))
                Buffer.BlockCopy(choice,off+stride-8,dst,pos+off+stride-8,8);
        }
        byte[] check=DxtCodec.Decode(dst,pos,w,h,type);
        for(int p=3;p<src.Length;p+=4)
            if(src[p]!=check[p]) throw new InvalidDataException("Alpha readback");
    }

    // Retain the game's large-scale colour, ruts and marking layout. Extract
    // only the short-range luminance variations from the four material samples.
    static volatile float[][] detail;
    internal static void LoadSheet(Stream stream)
    {
        var fields=new float[4][];
        using (var sheet=new System.Drawing.Bitmap(stream)) {
            if(sheet.Width!=1254 || sheet.Height!=1254)
                throw new InvalidDataException("Unexpected material atlas");
            for(int k=0;k<4;k++) {
                const int n=544;
                double[] sum=new double[(n+1)*(n+1)];
                var source=new float[n*n];
                for(int y=0;y<n;y++) {
                    double row=0;
                    for(int x=0;x<n;x++) {
                        var c=sheet.GetPixel(41+627*(k%2)+x,41+627*(k/2)+y);
                        row+=(source[y*n+x]=(c.B*29+c.G*150+c.R*77)/256f);
                        sum[(y+1)*(n+1)+x+1]=sum[y*(n+1)+x+1]+row;
                    }
                }
                var field=fields[k]=new float[512*512];
                for(int y=0;y<512;y++)for(int x=0;x<512;x++) {
                    int i=(n+1)*y+x,j=i+33*(n+1);
                    double avg=(sum[j+33]-sum[j]-sum[i+33]+sum[i])/1089;
                    field[512*y+x]=source[(y+16)*n+x+16]-(float)avg;
                }
            }
        }
        // Publish the full, immutable sheet in a single step before parallel jobs.
        detail=fields;
    }

    static int Fold(int x) { x&=1023;return x>511 ? 1023-x:x; }

    static byte[] CloseSurface(byte[] file,int type,int seed,Job job)
    {
        int id=job.kind=="dirt"?0:job.kind=="asphalt"?1:job.kind=="gravel"?2:3;
        float[] field=detail[id];
        int w=BitConverter.ToInt32(file,8),h=BitConverter.ToInt32(file,12);
        int target=job.large || job.metres>=400 ? 1024:512;
        if(Math.Max(w,h)>=target)return file;
        int layers=Math.Max(w,h)*2<target ? 2:1;
        byte[] source=DxtCodec.Decode(file,24,w,h,type);
        for(int i=0;i<layers;i++) {
            source=Double(source,w,h);
            w*=2;h*=2;
        }
        // Alternate reflected and diagonal samples to break repeated rocks.
        // Taper the extra relief inside the tile border on mixed UV islands.
        float gain=id==0?.79f:id==1?.59f:id==2?.68f:.78f;
        int x0=seed&1023,y0=(seed>>11)&1023;
        for(int y=0;y<h;y++)for(int x=0;x<w;x++){
            int p=(y*w+x)*4;
            if(source[p+3]==0 || (id==1 && Painted(source,p)))continue;
            float l=Y(source,p);
            float mask=Sat((252-l)/(id==3?24:56))*Sat((l-6)/40);
            float border=Sat(Math.Min(Math.Min(x,w-1-x),Math.Min(y,h-1-y))/5f);
            float a=field[Fold(y+y0)*512+Fold(x+x0)];
            float b=field[Fold(x+y+x0)*512+Fold(y-x+183-y0)];
            float d=(.83f*a+.42f*b)*gain*border*mask;
            d=Math.Max(-54,Math.Min(57,d));
            source[p]=Byte(source[p]+d*1.04f);
            source[p+1]=Byte(source[p+1]+d);
            source[p+2]=Byte(source[p+2]+d*.96f);
        }
        var blocks=new List<byte[]>();
        int size=file.Length;
        for(int i=0;i<layers;i++) {
            var part=DxtCodec.Encode(source,w>>i,h>>i,type);
            var decoded=DxtCodec.Decode(part,0,w>>i,h>>i,type);
            for(int p=3;p<source.Length;p+=4)if(decoded[p]!=source[p])
                throw new InvalidDataException("New mip coverage changed");
            blocks.Add(part);size+=part.Length;
            if(i+1<layers){
                var small=new byte[w*h];
                for(int j=0;j<w*h/4;j++){
                    int p=8*(j/(w/2)*w+j%(w/2));
                    for(int t=0;t<3;t++)
                        small[j*4+t]=(byte)((source[p+t]+source[p+4+t]+source[p+4*w+t]+source[p+4*w+4+t]+2)/4);
                    small[j*4+3]=source[p+3];
                }
                source=small;
            }
        }
        var dst=new byte[size];
        Buffer.BlockCopy(file,0,dst,0,24);
        Buffer.BlockCopy(BitConverter.GetBytes(w),0,dst,8,4);
        Buffer.BlockCopy(BitConverter.GetBytes(h),0,dst,12,4);
        Buffer.BlockCopy(BitConverter.GetBytes(BitConverter.ToInt32(file,20)+layers),0,dst,20,4);
        int offset=24;
        foreach(var part in blocks){ Buffer.BlockCopy(part,0,dst,offset,part.Length);offset+=part.Length; }
        Buffer.BlockCopy(file,24,dst,offset,file.Length-24);
        return dst;
    }

    static void CheckKey(string key)
    {
        if(!System.Text.RegularExpressions.Regex.IsMatch(key,@"^stage_[0-9a-f]{64}(_hd)?\.tex$"))
            throw new InvalidDataException(key);
    }

    internal static byte[] Transform(byte[] input,string key,Job job)
    {
        CheckKey(key);
        if(detail==null)throw new InvalidOperationException("Load the ground material sheet before transforming roads.");
        byte[] source=input;
        int w=BitConverter.ToInt32(source,8),h=BitConverter.ToInt32(source,12);
        int fmt=BitConverter.ToInt32(source,16),levels=BitConverter.ToInt32(source,20);
        if(w<32 || h<32 || levels<4 || (fmt!=0x31545844 && fmt!=0x33545844))
            throw new InvalidDataException(key);
        int type=fmt==0x31545844?1:3;
        byte[] file;
        if(job.large) {
            byte[] enlarged=Double(DxtCodec.Decode(source,24,w,h,type),w,h);
            w*=2; h*=2;
            byte[] encoded=DxtCodec.Encode(enlarged,w,h,type);
            file=new byte[source.Length+encoded.Length];
            Buffer.BlockCopy(source,0,file,0,24);
            Buffer.BlockCopy(BitConverter.GetBytes(w),0,file,8,4);
            Buffer.BlockCopy(BitConverter.GetBytes(h),0,file,12,4);
            Buffer.BlockCopy(BitConverter.GetBytes(levels+1),0,file,20,4);
            Buffer.BlockCopy(encoded,0,file,24,encoded.Length);
            Buffer.BlockCopy(source,24,file,24+encoded.Length,source.Length-24);
        } else file=(byte[])source.Clone();
        int pos=24,seed=Convert.ToInt32(key.Substring(6,8),16);
        float[] delta=null;
        int top=job.large?1:0;
        for(int mip=0;mip<top+3 && w>=16 && h>=16;mip++) {
            byte[] pixels=DxtCodec.Decode(file,pos,w,h,type);
            if(mip==0) delta=new Surface(w,h,seed,job).Detail(pixels);
            float gain=mip<=top?1f:mip==top+1?.88f:.56f;
            Encode(file,pos,pixels,w,h,type,delta,gain,job.kind=="asphalt",mip<top);
            delta=Reduce(delta,w,h);
            pos+=type==1?w*h/2:w*h;
            w/=2;h/=2;
        }
        return CloseSurface(file,type,seed,job);
    }

    static void Build(string dir,string key,Job job)
    {
        CheckKey(key);
        byte[] source=File.ReadAllBytes(Path.Combine(dir,"source",key));
        File.WriteAllBytes(Path.Combine(dir,"processed",key),Transform(source,key,job));
    }

    static void Main(string[] args)
    {
        string dir=Path.GetFullPath(args[0]);
        using(var stream=File.OpenRead(args[1]))LoadSheet(stream);
        var jobs=new JavaScriptSerializer().Deserialize<Dictionary<string,Job>>(
            File.ReadAllText(Path.Combine(dir,"jobs.json")));
        Parallel.ForEach(jobs,new ParallelOptions{MaxDegreeOfParallelism=5},j=>Build(dir,j.Key,j.Value));
        Console.WriteLine("Validated {0} material chains and their alpha planes.",jobs.Count);
    }
}
