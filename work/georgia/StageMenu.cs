// Single Stage at 800 x 600. Draw the four straight-alpha textures in
// logical coordinates so the non-square D3D blit preserves type proportions.
using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.Globalization;
using System.IO;
using System.Runtime.InteropServices;

internal static class StageMenu {
    const int White=0xffffff, Blue=0x0089cd, Navy=0x003572;
    const PixelFormat Format=PixelFormat.Format32bppArgb;
    static Color Ink(int rgb) { return Color.FromArgb(unchecked((int)0xff000000)|rgb); }

    static GraphicsPath Round(float x,float y,float w,float h,float r) {
        var path=new GraphicsPath();
        float d=r*2;
        path.AddArc(x,y,d,d,180,90);
        path.AddArc(x+w-d,y,d,d,270,90);
        path.AddArc(x+w-d,y+h-d,d,d,0,90);
        path.AddArc(x,y+h-d,d,d,90,90);
        path.CloseFigure();
        return path;
    }

    static LinearGradientBrush Shade(float y,float height,int[] rgb,params float[] stops) {
        var brush=new LinearGradientBrush(new PointF(0,y),new PointF(0,y+height),Color.Black,Color.White);
        var colors=Array.ConvertAll(rgb,Ink);
        brush.InterpolationColors=new ColorBlend { Colors=colors, Positions=stops };
        return brush;
    }

    // The front end has very tight, proportional mixed-case lettering. Keep
    // a common baseline for each line, including descenders and punctuation.
    static void Type(Graphics g,string text,int color,float x,float y,float size,
                     float maxWidth,bool center=false) {
        using(var path=new GraphicsPath())
        using(var family=new FontFamily("Tahoma"))
        using(var font=new Font(family,100,FontStyle.Regular,GraphicsUnit.Pixel))
        using(var sf=(StringFormat)StringFormat.GenericTypographic.Clone())
        using(var fill=new SolidBrush(Ink(color))) {
            sf.FormatFlags|=StringFormatFlags.MeasureTrailingSpaces;
            float offset=0;
            foreach(char ch in text) {
                string s=ch.ToString();
                if(ch!=' ') path.AddString(s,family,0,100,new PointF(offset,0),sf);
                offset+=g.MeasureString(s,font,PointF.Empty,sf).Width-5f;
            }
            var b=path.GetBounds();
            float sy=size/100,sx=Math.Min(sy,maxWidth/b.Width);
            float left=x-(center?sx*b.Width/2:0);
            using(var m=new Matrix(sx,0,0,sy,left-b.X*sx,y-sy*family.GetCellAscent(FontStyle.Regular)*100/family.GetEmHeight(FontStyle.Regular))) {
                path.Transform(m);
                g.FillPath(fill,path);
            }
        }
    }

    // The selected country has a bright aluminium rim and a black lower
    // lip. Inactive countries have blue light spilling onto the carbon.
    static void Country(Graphics g,bool active) {
        if(active) {
            using(var rim=Round(1,1,142,34,17))
            using(var brush=Shade(1,34,new[]{White,0x646469,0x181821,0x3e3e41,0xb7b7bd},0,.23f,.65f,.92f,1))
                g.FillPath(brush,rim);
            using(var edge=Round(2.5f,2.4f,139,31,15.5f))
            using(var brush=Shade(2,32,new[]{0x919195,0x47474e,0x16161b},0,.5f,1))
                g.FillPath(brush,edge);
            var saved=g.Save();
            using(var clip=Round(3,3,138,30,15))g.SetClip(clip);
            using(var dark=new SolidBrush(Color.FromArgb(120,12,12,20)))
            using(var glint=new SolidBrush(Color.FromArgb(75,239,239,243)))
            for(int j=0;j<22;j++)
                for(int i=0;i<44;i++) {
                    float x=3.35f*i+1.65f*(j%2),y=1.6f*j;
                    g.FillEllipse(dark,x,y,1.4f,1.9f);
                    g.FillEllipse(glint,x+.2f,y,1.1f,.8f);
                }
            g.Restore(saved);
        } else {
            using(var glow=new SolidBrush(Color.FromArgb(21,0,179,248)))
            for(int i=0;i<7;i++)
                using(var halo=Round(1+i,1+i,142-i*2,34-i*2,17-i))g.FillPath(glow,halo);
        }
        using(var shadow=Round(6,5,132,26.8f,13.4f))
        using(var brush=Shade(5,27,new[]{0x031621,0x004576,0x084963,0x777e84},0,.25f,.76f,1))
            g.FillPath(brush,shadow);
        using(var pill=Round(7.5f,6.3f,129,23.5f,11.75f))
        using(var brush=Shade(6,24,new[]{0x016da1,0x00b8ff,0x0096e0,0x00608e,0x003047},0,.17f,.38f,.71f,1))
            g.FillPath(brush,pill);
        Type(g,"Georgia",active?White:Navy,72,25,17.2f,114,true);
    }

    static void Oval(Graphics g,float x,float y,float width,string text,bool selected,bool launch) {
        // Recessed rim and rolled highlight, with a bank of punched dimples.
        float a=x-width/2;
        using(var shadow=Shade(y-19,39,new[]{0x606063,0x101014,0x57575c,0xfefeff},0,.2f,.74f,1))
            g.FillEllipse(shadow,a-2,y-18,width+4,37);
        using(var rim=Shade(y-18,36,new[]{0x111113,0x363638,0x555559,0x99999d},0,.32f,.78f,1))
            g.FillEllipse(rim,a,y-17,width,34);
        int[] silver={0x88888d,White,White,0xcacacd,0x9a9a9d,0x505054};
        int[] blue={0x004165,0x00b6ff,0x009ce8,0x0071aa,0x005987,0x002638};
        using(var face=Shade(y-15.5f,31,selected?blue:silver,0,.12f,.4f,.62f,.83f,1))
            g.FillEllipse(face,a+2,y-15.5f,width-4,31);
        using(var path=new GraphicsPath()) {
            path.AddEllipse(a+1,y-16.5f,width-2,33);
            using(var wash=new PathGradientBrush(path)) {
                wash.CenterPoint=new PointF(x+width*.21f,y-4);
                wash.CenterColor=Color.Transparent;
                wash.SurroundColors=new[]{Color.FromArgb(100,14,14,24)};
                wash.FocusScales=new PointF(.84f,.72f);
                g.FillPath(wash,path);
            }
        }
        using(var dark=new SolidBrush(Color.FromArgb(selected?88:60,25,28,44)))
        using(var light=new SolidBrush(Color.FromArgb(150,255,255,255))) {
            int nx=launch?6:3;
            for(int j=-1;j<=1;j++)
                for(int i=0;i<nx;i++) {
                    float px=a+17+5.25f*i+(j==0?0:1.75f),py=y+4.9f*j;
                    g.FillEllipse(light,px-1.6f,py-1,3.55f,3.5f);
                    g.FillEllipse(dark,px-1.8f,py-1.65f,3.45f,3.16f);
                    g.FillEllipse(light,px-.8f,py,1.9f,1.28f);
                }
        }
        Type(g,text,selected?White:launch?0x61617a:0x47475b,x+(launch?3:9),y+4.2f,
             launch?13.2f:13.6f,width-(launch?55:42),true);
    }

    static void Screen(Graphics g,float top,float h) {
        // Recesses align with both stock windows. Cover the original captions
        // with opaque blue and leave the carbon and silver around them visible.
        using(var rim=Round(7.5f,top,353,h,15))
        using(var metal=Shade(top,h,new[]{0x353538,0x07070a,0x606065,0x96969c,White},0,.05f,.52f,.94f,1))
            g.FillPath(metal,rim);
        using(var inset=Round(10.2f,top+2.7f,347.4f,h-5.3f,12.6f))
        using(var blue=Shade(top+2.6f,h-5,new[]{0x002c41,0x006a9f,Blue,Blue,0x0075af},0,.043f,.104f,.955f,1)) {
            g.FillPath(blue,inset);
            var state=g.Save();
            g.SetClip(inset);
            for(int i=0;i<14;i++) {
                using(var shadow=new Pen(Color.FromArgb(13-i,0,20,40),1)) {
                    g.DrawLine(shadow,10+i*.55f,top,10+i*.55f,top+h);
                    g.DrawLine(shadow,358-i*.55f,top,358-i*.55f,top+h);
                }
            }
            g.Restore(state);
        }
    }

    sealed class Route {
        internal readonly PointF[] line,profile;
        internal readonly string distance,start,finish;
        internal Route(BinaryReader data) {
            int n=data.ReadInt32();
            distance=(data.ReadSingle()/1000).ToString("F2",CultureInfo.InvariantCulture)+" Km";
            float west=float.MaxValue,north=west,low=west,east=float.MinValue,south=east,high=east;
            line=new PointF[n];
            profile=new PointF[n];
            for(int i=0;i<n;i++) {
                float x=data.ReadSingle(),height=data.ReadSingle(),z=data.ReadSingle();
                west=Math.Min(west,x); east=Math.Max(east,x);
                north=Math.Min(north,z); south=Math.Max(south,z);
                low=Math.Min(low,height); high=Math.Max(high,height);
                line[i]=new PointF(x,z);
                profile[i]=new PointF(i,height);
            }
            start=Math.Round(profile[0].Y)+" m";
            finish=Math.Round(profile[n-1].Y)+" m";
            float scale=65/Math.Max(south-north,east-west);
            for(int i=0;i<n;i++) {
                line[i]=new PointF(289+(line[i].X-(west+east)/2)*scale,388+(line[i].Y-(north+south)/2)*scale);
                profile[i]=new PointF(55+148f*i/(n-1),410-16*(profile[i].Y-low)/Math.Max(1,high-low));
            }
        }
    }

    static void Pressing(Graphics g,PointF[] points,float width) {
        using(var shade=new Pen(Ink(0x666671),width))
        using(var light=new Pen(Ink(0xfafafa),width+.3f)) {
            shade.LineJoin=light.LineJoin=LineJoin.Round;
            shade.StartCap=light.StartCap=shade.EndCap=light.EndCap=LineCap.Round;
            var state=g.Save();
            g.TranslateTransform(.3f,1);
            g.DrawLines(light,points);
            g.Restore(state);
            g.DrawLines(shade,points);
        }
    }

    static void Bolt(Graphics g,float x,float y) {
        using(var rim=Shade(y-5,10,new[]{0x52525a,White},0,1))
            g.FillEllipse(rim,x-5,y-5,10,10);
        using(var face=Shade(y-4,8,new[]{White,0xb0b0b5,0x73737a},0,.49f,1))
            g.FillEllipse(face,x-4,y-4,8,8);
        using(var socket=Shade(y-2,4,new[]{0x19191b,0xbfbfc1},0,1))
            g.FillEllipse(socket,x-2,y-2,4,4);
    }

    static void ConsoleBase(Graphics g,Route route,int stage) {
        // The native launcher sits at (528,448). A single cast-metal sill
        // covers the other three inactive buttons even if RCX still paints them.
        using(var shape=Round(28,341,326,95,21))
        using(var edge=Shade(340,97,new[]{0x28282d,0xcacacf,White,0x535359,0x292934},0,.04f,.37f,.89f,1))
            g.FillPath(edge,shape);
        using(var shape=Round(30,343,322,90,19))
        using(var body=Shade(342,92,new[]{0xfdfdff,0xd1d1d6,0xc4c4ca,0xf2f2f4,0xaaaab1},0,.24f,.46f,.92f,1))
            g.FillPath(body,shape);
        Bolt(g,338,356);
        Bolt(g,338,420);
        Bolt(g,43,420);
        Oval(g,107,363,137,"STAGE "+stage,false,true);
        Pressing(g,route.line,2.1f);
        Pressing(g,route.profile,1.3f);
        foreach(var p in new[]{route.line[0],route.line[route.line.Length-1]}) {
            g.FillEllipse(Brushes.White,p.X-2.8f,p.Y-2.4f,6,6);
            using(var dot=new SolidBrush(Ink(Navy)))g.FillEllipse(dot,p.X-2.8f,p.Y-3.1f,5.6f,5.6f);
        }
        Type(g,"© OpenStreetMap contributors",0x545461,129,425,9.3f,175,true);
    }

    static void Card(Graphics g,Route route,bool turtle) {
        // geTab in the renderer uses y=99..135 in 800 x 600 space.
        Oval(g,96.5f,32,152,"Sabaduri Forest",!turtle,false);
        Oval(g,263,32,152,"Turtle Lake Uphill",turtle,false);
        Screen(g,63,135);
        Screen(g,204,135);
        string[] labels={"Rally Name:","Stage Name:","Stage Length:","Weather:",
                         "Surface Type:","Start Height:","Finish Height:"};
        string[] values={"Georgian Rally",turtle?"Turtle Lake Uphill":"Sabaduri Forest",
                         route.distance,turtle?"Late summer, dry and clear":"Early autumn",
                         "Tarmac 100%",route.start,route.finish};
        for(int i=0;i<labels.Length;i++) {
            Type(g,labels[i],White,27,90+16*i,13.3f,111);
            Type(g,values[i],White,145,90+16*i,13.3f,197);
        }
        string[] briefing=turtle?new[]{
            "The road climbs out of Vake Park and winds through",
            "the woods above Tbilisi. Brake early for the first",
            "hairpin and carry your speed out of the second.",
            "Look for the stone tower on the right as you turn",
            "sharp left for the final climb to Turtle Lake."
        }:new[]{
            "The road to Tianeti winds through Sabaduri Forest.",
            "A short climb leads to a long descent between the",
            "trees. Watch for bends that tighten in the shade",
            "and keep off the fallen leaves at the edge of the",
            "tarmac, particularly under braking."
        };
        for(int i=0;i<briefing.Length;i++)
            Type(g,briefing[i],White,28,229+16*i,13.3f,311);
        ConsoleBase(g,route,turtle?2:1);
    }

    static void Texture(string file,int width,int height,int w,int h,Action<Graphics> draw) {
        using(var bitmap=new Bitmap(width,height,Format)) {
            using(var g=Graphics.FromImage(bitmap)) {
                g.SmoothingMode=SmoothingMode.AntiAlias;
                g.ScaleTransform((float)width/w,(float)height/h);
                draw(g);
            }
            var b=bitmap.LockBits(new Rectangle(0,0,width,height),ImageLockMode.ReadOnly,Format);
            try {
                byte[] pixels=new byte[width*height*4];
                if(b.Stride!=width*4)throw new InvalidDataException("Unexpected selector pitch");
                Marshal.Copy(b.Scan0,pixels,0,pixels.Length);
                File.WriteAllBytes(file,pixels);
            } finally { bitmap.UnlockBits(b); }
        }
    }

    public static void Write(string folder) {
        using(var input=new BinaryReader(Console.OpenStandardInput()))
        for(int i=0;i<2;i++) {
            bool second=i==1;
            var route=new Route(input);
            Texture(Path.Combine(folder,"georgia"+i+".bgra"),512,128,144,36,g=>Country(g,second));
            Texture(Path.Combine(folder,second?"georgia-card2.bgra":"georgia-card.bgra"),
                    1024,1024,360,440,g=>Card(g,route,second));
        }
    }
}
