using System;
using System.IO;
using System.Drawing;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;
class Inspect {
    // View original, precomputed mip images at 1:1, with no image resampling.
    static void Main(string[] argv) {
        var lines=File.ReadAllLines("review.tsv");
        int missing=0;
        using(var sw=new StreamWriter("stats.tsv"))
        using(var font=new Font("Arial",9,FontStyle.Bold)){
            for(int i=0;i<lines.Length;i+=300) {
                using(var sheet=new Bitmap(20*67,15*81))
                using(var g=Graphics.FromImage(sheet)) {
                    g.Clear(Color.FromArgb(32,32,32));
                    for(int id=i;id<Math.Min(i+300,lines.Length);++id) {
                        var cols=lines[id].Split('\t');
                        var file=Path.Combine("..","texture_work","input",cols[1]);
                        if(!File.Exists(file)){missing++;continue;}
                        var b=File.ReadAllBytes(file);
                        int w=BitConverter.ToInt32(b,8),h=BitConverter.ToInt32(b,12),fmt=BitConverter.ToInt32(b,16),levels=BitConverter.ToInt32(b,20),offset=24;
                        int t=fmt<100?0:(fmt>>24)-48;
                        while((w>64||h>64)&&levels>1) {
                            offset+=t==0?4*w*h:t==1?w*h/2:w*h;
                            w/=2;h/=2;--levels;
                        }
                        if(w<4||h<4||w>64||h>64){Console.WriteLine("Skipped "+id);continue;}
                        byte[] p;
                        if(t==0){p=new byte[4*w*h]; Buffer.BlockCopy(b,offset,p,0,p.Length);}
                        else p=DxtCodec.Decode(b,offset,w,h,t);
                        int blue=0,green=0,red=0,sharp=0,alpha=0;
                        double sum=0,sq=0;
                        for(int j=0;j<w*h;j++){
                            int m=j*4;
                            blue+=p[m];green+=p[m+1];red+=p[m+2];
                            double y=.114*p[m]+.587*p[m+1]+.299*p[m+2];
                            sum+=y;sq+=y*y;
                            if(p[m+3]<255)alpha++;
                            if(j%w>0)sharp+=Math.Abs(p[m+1]-p[m-3]);
                        }
                        int size=w*h;
                        sw.WriteLine(String.Join("\t",id,red/size,green/size,blue/size,(int)Math.Sqrt(Math.Max(0,sq/size-sum*sum/size/size)),sharp/size,alpha));
                        int x=(id%20)*67,ypos=(id-i)/20*81;
                        g.DrawString(id.ToString(),font,Brushes.White,x,ypos);
                        using(var im=new Bitmap(w,h,PixelFormat.Format32bppArgb)){
                            var d=im.LockBits(new Rectangle(0,0,w,h),ImageLockMode.WriteOnly,PixelFormat.Format32bppArgb);
                            Marshal.Copy(p,0,d.Scan0,p.Length);
                            im.UnlockBits(d);
                            g.DrawImageUnscaled(im,x+(64-w)/2,ypos+16+(64-h)/2);
                        }
                    }
                    sheet.Save("inspect_"+i+".png",ImageFormat.Png);
                }
            }
        }
        Console.WriteLine("Missing: "+missing);
    }
}
