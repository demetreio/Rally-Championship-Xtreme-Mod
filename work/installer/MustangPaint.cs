using System;
using System.Collections.Generic;

// One UV chart for both models. Colours are straight RGB, written to RCX
// in BGRA order. Keep the rigged driver's patch in the lower left corner.
internal static class MustangPaint {
    const int White=0xf7f3e7,Blue=0x14558b,Dark=0x12161a;
    static int Clip(int n){return Math.Max(0,Math.Min(255,n));}
    static int Rgb(int r,int g,int b){return (Clip(r)<<16)|(Clip(g)<<8)|Clip(b);}
    static int Metal(double g){int m=(int)g;return Rgb(m-3,m,m+5);}
    static int Shade(int color,double k){return Rgb((int)((color>>16)*k),(int)(((color>>8)&255)*k),(int)((color&255)*k));}
    static double Sq(double v){return v*v;}
    static double R(double a,double b){return Math.Sqrt(a*a+b*b);}
    static int Stripe(double x){return Math.Abs(x)>.025 && Math.Abs(x)<.275?Blue:White;}
    static readonly Dictionary<char,int[]> Letters=new Dictionary<char,int[]>{
        {'G',new[]{30,33,32,39,33,33,30}}, {'T',new[]{63,12,12,12,12,12,12}},
        {'3',new[]{62,3,3,30,3,3,62}}, {'5',new[]{63,48,48,62,3,3,62}},
        {'0',new[]{30,51,51,51,51,51,30}}, {'.',new[]{0,0,0,0,0,24,24}},
        {'6',new[]{30,48,48,62,51,51,30}}, {'9',new[]{30,51,51,31,3,3,30}},
        {'1',new[]{12,28,12,12,12,12,30}}, {' ',new int[7]}
    };
    static bool Label(double x,double y,double w,double h,string text){
        if(y<0 || y>=h || x<0 || x>=w)return false;
        int col=(int)(7*text.Length*x/w),row=(int)(7*y/h);
        return (Letters[text[col/7]][row] & (32>>(col%7)))!=0;
    }
    static int Flank(double z,double h,bool left){
        // Pinstripes, lettering oriented separately on each rocker, shallow
        // recess behind the front arch and a rising crease into the haunch.
        int color=White;
        if(z> -1.08 && z<1.10){
            double f=Math.Abs(h-.297);
            if(f<=.028 || (f>.039 && f<=.051))color=Blue;
            if(z>-.977 && z<-.576 && f<.038){
                double x=(left?z+.965:-.588-z)+.16*(.298-h);
                color=Label(x,.325-h,.377,.055,"G.T.350")?Blue:White;
            }
        }
        double recess=Math.Min(Math.Min(h-.39,.704-h),(.81+.325*(h-.39)-z));
        if(z> -1.885 && recess>=0){
            if(recess<.013 && h<.62)return 0xfffdf3;
            if(h>.612)color=Shade(White,1-.244*Math.Max(0,(h-.634)/.07));
        }
        if(Math.Abs(z+.54+.032*(h-.57))<.0036 || Math.Abs(z-.65-.15*(h-.57))<.0036 ||
           (Math.Abs(h-.247)<.003 && z>-.53 && z<.60))return 0x5e5b54;
        if(Math.Abs(z+1.968-.096*(h-.583))<.003 || Math.Abs(z-2.31+.084*(h-.691))<.003)return 0x928e83;
        return Shade(color,.78+.22*Math.Min(1,Math.Max(0,(h-.22)*1.8))+.035*Math.Max(0,1-Math.Abs(h-.79)*14));
    }

    static int Face(double x,double h,bool rear){
        double u=Math.Abs(x);
        if(h<.433 && u<.173 && h>.284){
            if(u>.16 || h<.296 || h>.422)return Metal(169);
            if(Label((rear?-x:x)+.137,.386-h,.28,.066,"GT 65"))return 0xffe7a5;
            return 0x132339;
        }
        if(rear){
            if(Math.Abs(h-.831)<.004 && u<.695 || Math.Abs(u-.702)<.003 && h>.824)return Shadow;
            if(Math.Abs(h-.597)<.009)return Shade(Stripe(x),.47);
            if(x<-.315 && x>-.456 && Math.Abs(h-.725)<.024)
                return Label(-x-.319,.74-h,.136,.029,"GT350")?Dark:Metal(179);
            if(R(x,h-.883)<.016)return Metal(98);
            return Shade(Stripe(x),.95-.17*Math.Min(1,Math.Abs(h-.703)*9)+.09*(h>.85?1:0));
        }
        double border=Math.Min(.512-u+.018*Math.Min(1,(h-.63)*10),Math.Min(h-.575,.825-h));
        if(border>-.006){
            if(border<.005)return Metal(210);
            if(border<.016)return Metal(65);
            // Driver's side tricolour grille badge.
            double dx=x-.38,dy=h-.705;
            if(Sq(dx/.04)+Sq(dy/.012)<1 || R(dx+.035,dy-.013)<.012 ||
               (Math.Abs(dx)<.06 && Math.Abs(dy-.013*Math.Sin(67*dx))<.004) ||
               (Math.Abs(dx)<.035 && dy>-.032 && dy<0 && Math.Abs(Math.Abs(dx)+.45*dy-.015)<.004))
                return Metal(225);
            if(Math.Abs(dx)<.016 && Math.Abs(dy)<.058)
                return x<.374?0xb92f24:x>.386?Blue:White;
            int i=(int)((x+1)*256),j=(int)(h*256);
            return Metal((i+j)%5==0 || (i-j)%5==0 ? 53:16);
        }
        if(u<.465 && h<.523 && h>.463)return Metal(u<.20?((int)(x*300)%2==0?107:43):21);
        if(R(u-.692,h-.708)<.12)return Metal(67);
        return Shade(Stripe(x),.87+.09*Math.Min(1,(h-.41)*3));
    }

    const int Shadow=0x454947;
    static int Glass(double h){
        double t=Math.Max(0,Math.Min(1,(h-699)/204));
        return Rgb((int)(102-49*t),(int)(138-68*t),(int)(144-68*t));
    }
    static int Lens(double x,double y,int index){
        double r=R(x,y),spec=Math.Max(0,1-R(x+.32,y+.48)*2.8);
        if(r>.925)return Metal(96+60*Math.Sin(r*115)-48*y);
        if(r>.884)return Metal(27);
        if(index==1){
            if(r>.74)return Metal(158+68*Math.Sin(r*82)+30*x);
            if(r>.668)return 0xcc442c;
            if(Math.Abs(y)<.124)return Label(.56-x,.094+y,1.12,.19,"GT350")?White:0xc23821;
            if(Math.Abs(x)<.29 && Math.Abs(y)<.48)return Blue;
            return Metal(220-55*y);
        }
        if(index==2){
            int a=(int)(16*Math.Sin(r*77)-36*y+70*spec);
            return Rgb(197+a,91+a,3+a/3);
        }
        double rib=((int)(Math.Abs(x)*38)%3)*23+((int)(Math.Abs(y)*38)%5)*8;
        double reflection=42*Math.Sin(8*y+3*x)+35*Math.Cos(4*x-5*y);
        return Metal(143+22*y+reflection+116*spec+rib-31);
    }
    static int Paint(double u,double v){
        if(v<360)return Flank(.14+(u-512)/212,.97-((v<180?v:v-180)-12)/212,v<180);
        if(v<549)return Face((u-(u>512?768:256))/256,.96-(v-376)/224,u>512);
        if(v<686)return Shade(Stripe((u-512)/500),.978+.032*(1-Math.Abs(u-512)/512));
        if(v>920){
            if(u<280)return White;
            if(u<360)return 0x101215;
            if(u<440)return 0x999fa5;
            if(u<520)return 0xecf3fa;
            if(u<600)return Shadow;
            return Blue;
        }
        if(u>=663)return Glass(v);
        if(v>877){
            double d=Math.Abs(237-u);
            if(d>26 || v<883 || v>908)return Metal(147+79*Math.Sin(.81*u)+44*Math.Sin(.68*v));
            if(d>23 || v<884 || v>907)return Dark;
            double dot=((int)(u*.6)%2)*13+((int)(v*.9)%2)*9;
            int value=(int)((v>892 && v<898?127:177)+dot+39*Math.Cos((u-237)*.116));
            return Rgb(value,10,19);
        }
        if(u<368)return Lens((u-282)/76,(v-797)/76,0);
        if(u<544)return Lens((u-456)/76,(v-797)/76,1);
        return Lens((u-602)/50,(v-797)/50,2);
    }
    static int Dirt(int u,int v){
        if(v>=549)return v<686?32:0;
        int row=v<360?v%180:v-360;
        int skirt=Math.Max(0,row-52);
        int spray=v<360?Math.Max(0,70-Math.Abs(Math.Abs(u-482)-290)):0;
        int grain=((u*1553+v*721+u*v*179)>>4)&63;
        return Clip(6+(skirt*skirt/78+spray)* (grain+34)/62);
    }

    // Five cast spokes, recessed lug nuts and polished triple lip. Keep the
    // original tread mapping for each tyre compound and all the small mips.
    static byte[] Wheels(byte[] source){
        // DXT3 uses one byte per pixel, with a 4x4 minimum at each mip.
        int size=24;
        for(int n=256;n>=1;n/=2)size+=Math.Max(16,n*n);
        byte[] tex=new byte[size];
        Buffer.BlockCopy(source,0,tex,0,24);
        tex[8]=tex[12]=0;tex[9]=tex[13]=1;tex[20]=9;
        byte[] pixels=new byte[256*256*4];
        var tread=DxtCodec.Decode(source,24,128,128,3);
        for(int y=0;y<256;y++)for(int x=0;x<256;x++){
            int p=(y*256+x)*4;
            double dx=x-194.9,dy=y-130, r=R(dx,dy),a=Math.Atan2(dy,dx);
            if(r>56 || y>222){
                Buffer.BlockCopy(tread,((y>>1)*128+(x>>1))*4,pixels,p,4);
                continue;
            }
            double spoke=Math.Cos(5*a+1.57),shine=Math.Sin(a*4)+.6*Math.Cos(a*9);
            double shade=22+6*Math.Cos(.95*r);
            if(r<42)shade=144+45*shine+44*Math.Sin(r*1.72);
            if(r<34)shade=spoke<-.16?43+11*Math.Sin(r/6):spoke<.14?224:144-dy+11*shine;
            if(r<13.8)shade=99+17*shine;
            if(Sq(r-11)+24*(1+spoke)<5)shade=195+28*shine;
            if(r<8)shade=165+64*Math.Sin(r*3)+23*shine;
            if(r<5)shade=127+12*shine;
            Set(pixels,p,Metal(shade),255);
        }
        int pos=24;
        for(int n=256;n>=1;n/=2){
            byte[] blocks=DxtCodec.Encode(pixels,Math.Max(4,n),Math.Max(4,n),3);
            Buffer.BlockCopy(blocks,0,tex,pos,blocks.Length);pos+=blocks.Length;
            if(n>4)Downsample(pixels,0,0,n);
        }
        return tex;
    }

    static void Set(byte[] b,int at,int rgb,int a){
        b[at]=(byte)rgb;b[at+1]=(byte)(rgb>>8);b[at+2]=(byte)(rgb>>16);b[at+3]=(byte)a;
    }
    static void Downsample(byte[] b,int start,int output,int n){
        for(int y=0;y<n/2;y++)for(int x=0;x<n/2;x++){
            int p=start+8*(y*n+x);
            for(int j=0;j<4;j++,p++)b[output++]=(byte)((b[p]+b[p+4]+b[p+4*n]+b[p+4*n+4]+2)/4);
        }
    }

    internal static byte[] Make(string name,byte[] source){
        // The two close-up front wheel models have actual five-spoke rims
        // sharing an 8x8 solid DXT1 material. Match the regular silver rims.
        if(name=="wheel01.tex"){
            const ushort silver=0xbdf8;
            byte[] rim=new byte[source.Length];
            Buffer.BlockCopy(source,0,rim,0,24);
            for(int i=24;i<rim.Length;i+=8){
                rim[i]=(byte)(silver&255);
                rim[i+1]=(byte)(silver>>8);
            }
            return rim;
        }
        if(name.StartsWith("wheel"))return Wheels(source);
        bool exterior=name=="exterior.tex",mud=name=="mudmap.tex";
        int n=exterior?1024:512,bytes=24;
        for(int k=n;k>0;k/=2){bytes+=k*k*4;if(mud)break;}
        byte[] b=new byte[bytes];Buffer.BlockCopy(source,0,b,0,24);
        b[9]=b[13]=(byte)(n/256);b[20]=(byte)(mud?1:exterior?11:10);
        for(int y=0;y<n;y++)for(int x=0;x<n;x++){
            int p=24+(y*n+x)*4;
            if(!exterior){
                Set(b,p,mud?0x684d38:0xbda991,Dirt(x*2,y*2));
            }else if(x<192 && y>693){
                Buffer.BlockCopy(source,24+4*((y/2)*512+x/2),b,p,4);
            }else{
                int color;
                if(y<550){
                    int r=0,g=0,blue=0;
                    for(int i=1;i<=3;i+=2)for(int j=1;j<=3;j+=2){
                        int sample=Paint(x+i*.25,y+j*.25);
                        r+=sample>>16;g+=(sample>>8)&255;blue+=sample&255;
                    }
                    color=Rgb(r/4,g/4,blue/4);
                }else color=Paint(x+.5,y+.5);
                Set(b,p,color,x>=663 && y>685 && y<920?42:255);
            }
        }
        if(!mud)for(int start=24;n>1;n/=2){
            int output=start+n*n*4;
            Downsample(b,start,output,n);start=output;
        }
        return b;
    }
}
