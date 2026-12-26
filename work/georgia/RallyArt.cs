using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.IO;
using System.Runtime.InteropServices;

// Encode the event poster in the same UV windows as the game's animated title
// panels. Scale the entire poster once before splitting, so the two sides meet.
static class RallyArt {
    const PixelFormat Format=PixelFormat.Format32bppArgb;
    static Bitmap Canvas(Image source,int width,int height,int y,int span) {
        var bitmap=new Bitmap(width,height,Format);
        using(var g=Graphics.FromImage(bitmap))
        using(var attr=new ImageAttributes()){
            g.CompositingMode=CompositingMode.SourceCopy;
            g.PixelOffsetMode=PixelOffsetMode.Half;
            g.InterpolationMode=InterpolationMode.HighQualityBicubic;
            attr.SetWrapMode(WrapMode.TileFlipXY);
            g.DrawImage(source,new Rectangle(0,y,width,span),0,0,source.Width,source.Height,GraphicsUnit.Pixel,attr);
        }
        return bitmap;
    }

    static void Texture(string file,Bitmap image,int x,int width){
        int height=image.Height, levels=1;
        for(int edge=Math.Max(width,height);edge>1;edge/=2)levels++;
        using(var output=new BinaryWriter(File.Create(file))){
            output.Write(0x0da7adde);output.Write(1);output.Write(width);output.Write(height);
            output.Write(21);output.Write(levels);
            using(var part=image.Clone(new Rectangle(x,0,width,height),Format)){
                for(int level=0;level<levels;level++){
                    using(var mip=level==0?(Bitmap)part.Clone():Canvas(part,width,height,0,height)){
                        var bits=mip.LockBits(new Rectangle(0,0,width,height),ImageLockMode.ReadOnly,Format);
                        try{
                            var row=new byte[width*4];
                            for(int i=0;i<height;i++){
                                Marshal.Copy(IntPtr.Add(bits.Scan0,i*bits.Stride),row,0,row.Length);
                                output.Write(row);
                            }
                        }finally{mip.UnlockBits(bits);}
                    }
                    width=Math.Max(width/2,1);height=Math.Max(height/2,1);
                }
            }
        }
    }

    public static void Write(string png,string folder){
        using(var source=new Bitmap(png)){
            // In the 800x600 menu the two logo halves use rows 120..390 of
            // 512. The 4x version covers the same area in the 4K renderer.
            using(var title=Canvas(source,2048,2048,120*4,271*4)){
                Texture(Path.Combine(folder,"stagegeo 1.tex"),title,0,1024);
                Texture(Path.Combine(folder,"stagegeo 2.tex"),title,1024,1024);
            }
            using(var logo=Canvas(source,512,512,128,256)){
                Texture(Path.Combine(folder,"RallyGeorgia.tex"),logo,0,512);
            }
        }
    }
}
