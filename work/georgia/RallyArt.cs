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

    static Color Ink(int rgb){ return Color.FromArgb(unchecked((int)0xff000000)|rgb); }

    static void Fill(Graphics g,int rgb,params float[] xy){
        var points = new PointF[xy.Length/2];
        for(int i=0;i<points.Length;i++)points[i]=new PointF(xy[2*i],xy[2*i+1]);
        using(var brush=new SolidBrush(Ink(rgb)))g.FillPolygon(brush,points);
    }

    static void Label(Graphics g,string text,int color,float x,float y,float w,float h,float slant){
        using(var path=new GraphicsPath())
        using(var family=new FontFamily("Arial"))
        using(var brush=new SolidBrush(Ink(color))){
            path.AddString(text,family,(int)FontStyle.Bold,100,PointF.Empty,StringFormat.GenericTypographic);
            RectangleF r=path.GetBounds();
            float sx=w/r.Width,sy=h/r.Height;
            using(var m=new Matrix(sx,0,-slant*sy,sy,x-sx*r.X+slant*sy*r.Bottom,y-sy*r.Y)){
                path.Transform(m);
                g.FillPath(brush,path);
            }
        }
    }

    // Lightweight screen-print illustration, drawn in 1024 x 542 design units.
    // The hills, skyline and road compose a poster, not a second track map.
    static Bitmap TurtlePoster(){
        var poster=new Bitmap(2048,1084,Format);
        const int navy=0x092e40, teal=0x105161, blue=0x197585, red=0xe83e32,
                  cream=0xfff5d6, gold=0xffb348, sand=0xffdb8b;
        var rng=new Random(25617);
        using(var g=Graphics.FromImage(poster)){
            g.ScaleTransform(2,2);
            g.SmoothingMode=SmoothingMode.AntiAlias;
            using(var sky=new LinearGradientBrush(new Point(0,0),new Point(0,255),
                                                  Ink(0xf97f43),Ink(cream)))
                g.FillRectangle(sky,0,0,1024,260);
            using(var sun=new SolidBrush(Ink(cream))){
                g.FillEllipse(sun,673,63,149,149);
                g.FillRectangle(sun,806,92,134,3);
                g.FillRectangle(sun,630,113,80,2);
                g.FillRectangle(sun,442,61,173,3);
            }
            // Receding ridgelines and the skyline across the valley.
            Fill(g,0xe68c5c,0,205,445,109,527,138,566,135,616,156,642,147,718,170,
                 765,171,810,146,853,154,923,122,957,138,1024,117,1024,300,0,300);
            Fill(g,0xa5665a,0,204,443,154,542,192,636,172,701,192,736,189,806,207,
                 870,164,960,147,1024,126,1024,300,0,300);
            Fill(g,0x645665,0,230,533,200,598,223,702,207,742,212,829,194,872,159,
                 924,149,950,138,1024,126,1024,310,0,310);
            // The broad-footed communications tower on the ridge above Tbilisi.
            using(var mast=new Pen(Ink(navy),2)){
                g.DrawLine(mast,895,38,895,146);
                g.DrawLine(mast,895,103,878,172);
                g.DrawLine(mast,895,103,912,165);
                for(int y=85;y<104;y+=5)g.DrawLine(mast,889,y,901,y);
                for(int y=113;y<155;y+=6){
                    float w=(y-100)*.225f;
                    g.DrawLine(mast,895-w,y,895+w,y+4);
                }
            }
            for(int i=0;i<120;i++){
                int x=532+i*4,w=rng.Next(4,14);
                int y=(int)(247-38*Math.Pow((x-528)/480.0,2))-rng.Next(8,33);
                Fill(g,i%4==0?sand:0xdd9266,x,y,x+w,y,x+w,270,x,270);
                Fill(g,0x745767,x+w-2,y,x+w+3,y+3,x+w+3,270,x+w-2,270);
                for(int b=y+4;b<248;b+=6)
                    Fill(g,cream,x+1,b,x+w-3,b,x+w-3,b+1,x+1,b+1);
            }
            Fill(g,teal,0,232,485,153,565,205,593,236,662,250,730,245,785,252,
                 831,230,911,197,970,192,1024,158,1024,319,0,319);
            Fill(g,blue,360,232,561,227,635,258,748,264,876,242,999,203,1024,203,1024,330,350,330);
            // Shoreline, lake reflection and broken bands of sunlight.
            Fill(g,0x93d8cf,427,264,1024,264,1024,389,427,396);
            Fill(g,0x36aebb,483,273,660,284,777,273,891,286,1024,274,1024,392,483,392);
            Fill(g,0x23879c,487,297,659,320,711,308,837,315,945,291,1024,284,1024,392,487,392);
            using(var glint=new Pen(Ink(cream),1)){
                for(int i=0;i<97;i++){
                    int y=rng.Next(264,354),x=747+rng.Next(-66,65);
                    g.DrawLine(glint,x,y,x+rng.Next(5,61),y);
                }
                glint.Color=Ink(0x70ccd0);
                for(int i=0;i<76;i++){
                    int y=rng.Next(273,357),x=rng.Next(574,978);
                    g.DrawLine(glint,x,y,x+rng.Next(12,74),y);
                }
            }
            // Trees and terraces on the nearer banks.
            Fill(g,navy,818,323,897,275,921,273,974,239,1024,211,1024,368,793,357);
            Fill(g,0xcd612e,350,265,607,321,756,330,823,309,955,298,1024,257,1024,542,355,542);
            Fill(g,gold,395,300,628,328,813,341,948,311,1024,284,1024,542,402,542);
            Fill(g,red,716,490,902,405,1024,351,1024,542,743,542);
            for(int i=0;i<58;i++){
                float x=rng.Next(829,1054),y=323-(x-830)*.39f+rng.Next(-9,9);
                Pine(g,x,y,rng.Next(23,88),i%4==0?blue:teal);
            }
            // One projected switchback. Independent edge and centre lines
            // follow the same cubic curves, expanding towards the foreground.
            using(var road=new GraphicsPath()){
                road.AddBezier(547,308,624,351,887,334,893,367);
                road.AddBezier(893,367,901,403,721,409,694,545);
                road.AddLine(694,545,1032,545);
                road.AddBezier(1032,545,845,486,985,412,929,363);
                road.AddBezier(929,363,882,323,629,348,547,304);
                road.CloseFigure();
                using(var asphalt=new SolidBrush(Ink(0x3b4052)))g.FillPath(asphalt,road);
                using(var edge=new Pen(Ink(cream),3))g.DrawPath(edge,road);
            }
            Fill(g,0x565263,732,542,764,499,820,460,853,451,815,485,792,542);
            Fill(g,cream,832,542,840,482,846,472,845,542);
            Fill(g,cream,855,456,886,419,890,418,861,456);
            using(var stripe=new Pen(Ink(cream),2)){
                stripe.DashPattern=new float[]{9,6};
                g.DrawBezier(stripe,889,417,950,350,908,352,744,337);
            }
            for(int i=0;i<6;i++){
                float t=i/5f,x=870-193*t,y=388+135*t*t,h=11+31*t;
                Fill(g,cream,x,y,x+h*.23f,y,x+h*.23f,y-h,x,y-h);
                Fill(g,red,x,y-.8f*h,x+h*.23f,y-.8f*h,x+h*.23f,y-.5f*h,x,y-.5f*h);
            }
            Fill(g,navy,0,0,395,0,554,154,597,227,631,335,639,404,584,542,0,542);
            for(int i=0;i<104;i++){
                int x=rng.Next(382,625);
                Pine(g,x,(x-382)*1.3f+35,rng.Next(53,151),navy);
            }
            for(int i=0;i<41;i++){
                int x=rng.Next(531,684);
                Pine(g,x,557,rng.Next(57,198),i%4==0?teal:navy);
            }
            // Layers of forest frame both edges of the type area.
            Fill(g,teal,0,0,180,0,312,43,390,40,440,59,321,57,166,63,0,90);
            for(int i=0;i<38;i++){
                int x=rng.Next(0,395);
                Pine(g,x,rng.Next(92,156),rng.Next(33,101),navy);
            }
            for(int i=0;i<41;i++){
                int x=rng.Next(-30,555);
                Pine(g,x,562,rng.Next(35,122),0x103c49);
            }
            Pine(g,1023,525,276,navy);
            Pine(g,975,483,131,teal);
            // Slanted race lettering and the Georgian five-cross flag.
            Label(g,"GEORGIAN",cream,54,164,444,90,.16f);
            Label(g,"RALLY",cream,52,268,310,90,.16f);
            Fill(g,0xffffff,391,278,511,278,511,358,391,358);
            Fill(g,red,443,278,459,278,459,358,443,358);
            Fill(g,red,391,310,511,310,511,326,391,326);
            foreach(int x in new[]{417,485})foreach(int y in new[]{294,342}){
                Fill(g,red,x-3,y-10,x+3,y-10,x+2,y-2,x+10,y-3,x+10,y+3,x+2,y+2,
                     x+3,y+10,x-3,y+10,x-2,y+2,x-10,y+3,x-10,y-3,x-2,y-2);
            }
            Fill(g,red,58,378,520,378,512,428,50,428);
            Label(g,"02",cream,68,390,40,26,.14f);
            Fill(g,cream,126,384,129,384,122,421,119,421);
            Label(g,"TURTLE LAKE UPHILL",cream,143,390,351,26,.14f);
        }
        return poster;
    }

    static void Pine(Graphics g,float x,float y,float h,int color){
        for(int level=0;level<4;level++){
            float tip=y-h+level*h*.18f,w=h*(.064f+.036f*level),baseY=tip+h*.4f;
            Fill(g,color,x,tip,x+w,baseY,x,baseY-h*.04f,x-w,baseY);
        }
    }

    static void Panels(Bitmap source,string folder,string suffix){
        // The two title halves use rows 120..390 in the game's 512-row atlas.
        using(var title=Canvas(source,2048,2048,120*4,271*4)){
            Texture(Path.Combine(folder,"stagegeo"+suffix+" 1.tex"),title,0,1024);
            Texture(Path.Combine(folder,"stagegeo"+suffix+" 2.tex"),title,1024,1024);
        }
        using(var logo=Canvas(source,512,512,128,256)){
            Texture(Path.Combine(folder,"RallyGeorgia"+suffix+".tex"),logo,0,512);
        }
    }

    public static void Write(string png,string folder){
        using(var source=new Bitmap(png))Panels(source,folder,"");
        using(var turtle=TurtlePoster())Panels(turtle,folder,"2");
    }
}
