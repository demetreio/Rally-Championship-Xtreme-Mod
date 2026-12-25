using System;
using System.IO;
using System.Drawing;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;

// Fixed-function A8R8G8B8 materials. Mip texels filter colour in premultiplied
// space so a transparent sky sample never turns into a white border.
static class WoodMaterials {
    static byte Byte(double n) { return (byte)Math.Max(0,Math.Min(255,n+.5)); }
    static double Sat(double n) { return Math.Min(1,Math.Max(0,n)); }
    static readonly int[,] bounds={
        {24,0,370,411,209},{500,0,751,413,627},{899,0,1201,412,1042},
        {0,431,417,818,208},{418,474,835,784,608},{898,418,1186,826,1046},
        {0,880,417,1222,209},{418,885,835,1223,627},{836,891,1254,1205,1041}
    };
    static byte[] Plant(Bitmap sheet, int kind) {
        int left=bounds[kind,0], top=bounds[kind,1],w=bounds[kind,2]-left,h=bounds[kind,3]-top;
        byte[] source=new byte[w*h*4];
        var locked=sheet.LockBits(new Rectangle(left,top,w,h),ImageLockMode.ReadOnly,PixelFormat.Format32bppArgb);
        for(int y=0;y<h;y++)Marshal.Copy(IntPtr.Add(locked.Scan0,y*locked.Stride),source,y*w*4,w*4);
        sheet.UnlockBits(locked);
        for(int i=0;i<source.Length;i+=4) {
            // The source has a translucent near-white matte. Retain the snow
            // on the sixth tree, including gaps between its outer branches.
            int low=Math.Min(source[i],Math.Min(source[i+1],source[i+2]));
            double mask=Sat((source[i+3]-190)/39.0)*Sat((kind==5?232-low:(kind==7?193:166)-low)/(kind==5?41.0:58.0));
            source[i+3]=Byte(mask*source[i+3]);
            if(mask>0 && kind!=5) {
                double matte=Math.Max(0,low-(kind==7?116:72))*.65;
                for(int c=0;c<3;c++)source[i+c]=Byte(source[i+c]-matte);
            }
        }
        byte[] pixels=new byte[512*512*4];
        double span=Math.Max(bounds[kind,4]-left,w-(bounds[kind,4]-left))*2+4;
        for(int y=0;y<512;y++)for(int x=0;x<512;x++){
            double u=bounds[kind,4]-left+(x-255.5)*span/512-.5,v=(y+.5)*(h+4)/512-2.5;
            if(u<0 || v<0 || u>=w-1 || v>=h-1)continue;
            int k=4*(y*512+x),j=4*((int)v*w+(int)u);
            Filter(source,pixels,j,k,w,u-(int)u,v-(int)v);
        }
        return pixels;
    }
    static void Filter(byte[] src,byte[] dst,int j,int k,int w,double u,double v){
        int l=j+4*w;
        double a=src[j+3]*(1-u)*(1-v),b=src[j+7]*u*(1-v),c=src[l+3]*(1-u)*v,d=src[l+7]*u*v;
        double weight=a+b+c+d;
        if(weight<.5)return;
        dst[k+3]=Byte(weight);
        for(int t=0;t<3;t++)
            dst[k+t]=Byte((a*src[j+t]+b*src[j+t+4]+c*src[l+t]+d*src[l+t+4])/weight);
    }
    // Tileable value noise for the rock, trunk and cut timber meshes.
    static double Hash(int x,int y){
        uint v=(uint)(x*72941+y*918733+971);
        v^=v>>16;v*=0x7feb352d;v^=v>>15;v*=0x846ca68b;v^=v>>16;
        return v/2147483648.0-1;
    }
    static double N(double x,double y,int sx,int sy){
        x=(x-Math.Floor(x))*sx;y=(y-Math.Floor(y))*sy;
        int i=(int)x,j=(int)y,m=(i+1)%sx,n=(j+1)%sy;
        x-=i;y-=j;x*=x*(3-2*x);y*=y*(3-2*y);
        return (Hash(i,j)*(1-x)+Hash(m,j)*x)*(1-y)+(Hash(i,n)*(1-x)+Hash(m,n)*x)*y;
    }
    static byte[] Solid(int kind){
        var pixels=new byte[256*256*4];
        for(int j=0;j<256;j++)for(int i=0;i<256;i++){
            int k=(j*256+i)*4;
            double x=i/256.0,y=j/256.0,g=Hash(i,j),a=N(x,y,5,5),b=N(x,y,17,17);
            double grain=g*13+N(x,y,65,65)*16,material;
            if(kind==9){
                double vein=Math.Abs(N(x+.035*b,y+.05*a,7,7)+grain*.004);
                double lichen=Sat((a+.42*b+grain*.013-.39)*4);
                material=133+a*21+b*18+grain*1.35-57*Sat(1-vein*15);
                pixels[k]=Byte(material*.96-lichen*42);
                pixels[k+1]=Byte(material-lichen*11);
                pixels[k+2]=Byte(material*1.02-lichen*21);
            } else if(kind==10) {
                double v=y+N(x,y,3,7)*.024+b*.008;
                double furrow=Math.Abs(N(x,v,9,38)+N(x,v,14,92)*.26);
                material=107+grain*.74+a*15+b*13+N(x,v,26,125)*21-57*Sat(1-furrow*4.4);
                pixels[k]=Byte(material*.65);pixels[k+1]=Byte(material*.81);pixels[k+2]=Byte(material);
            } else {
                double r=Math.Sqrt((x-.48)*(x-.48)+(y-.51)*(y-.51))+.015*a+.009*b;
                material=(181+grain*.6+a*11-29*Sat(4*Math.Sin(r*236)-3))*(r>.418?.54:1);
                pixels[k]=Byte(material*.57);pixels[k+1]=Byte(material*.78);pixels[k+2]=Byte(material);
            }
            pixels[k+3]=255;
        }
        return pixels;
    }
    static byte[] Finish(byte[] p,int n){
        var q=(byte[])p.Clone();
        for(int i=0;i<n*n;i++){
            int k=4*i;
            if(p[k+3]>0)continue;
            int best=0;
            for(int y=Math.Max(i/n-1,0);y<=Math.Min(i/n+1,n-1);y++)
            for(int x=Math.Max(i%n-1,0);x<=Math.Min(i%n+1,n-1);x++){
                int j=4*(y*n+x);
                if(p[j+3]>best){
                    best=p[j+3];Array.Copy(p,j,q,k,3);
                }
            }
        }
        return q;
    }
    internal static void Write(Stream png, Stream output){
        Write(png,output,null);
    }
    static void Write(Stream png, Stream destination, string preview){
        using(var sheet=new Bitmap(png))
        using(var output=new BinaryWriter(destination,System.Text.Encoding.UTF8,true)){
            if(sheet.Width!=1254 || sheet.Height!=1254)throw new InvalidDataException("Unexpected tree atlas");
            output.Write(0x31584457);
            for(int kind=0;kind<12;kind++){
                int n=kind<9?512:256;
                byte[] p=kind<9?Plant(sheet,kind):Solid(kind);
                while(n>=1){
                    byte[] display=kind<9?Finish(p,n):p;
                    if(n==128 && preview!=null){
                        using(var im=new Bitmap(n,n,PixelFormat.Format32bppArgb)){
                            var bits=im.LockBits(new Rectangle(0,0,n,n),ImageLockMode.WriteOnly,im.PixelFormat);
                            Marshal.Copy(display,0,bits.Scan0,display.Length);im.UnlockBits(bits);
                            im.Save(Path.Combine(preview,kind+".png"),ImageFormat.Png);
                        }
                    }
                    output.Write(display);
                    if(n==1)break;
                    var smaller=new byte[n*n];
                    for(int i=0;i<n*n/4;i++){
                        Filter(p,smaller,(i/(n/2)*n+i%(n/2))*8,i*4,n,.5,.5);
                        if(kind<9 && n>=16)smaller[i*4+3]=Byte(smaller[i*4+3]*1.057);
                    }
                    n/=2;p=smaller;
                }
            }
        }
    }
    static void Main(string[] args){
        using(var png=File.OpenRead(args[0]))
        using(var output=File.Create(args[1]))
            Write(png,output,args.Length>2?args[2]:null);
    }
}
