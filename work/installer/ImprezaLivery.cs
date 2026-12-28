using System;
using System.IO;
using System.Collections.Generic;

// Rally paint is generated locally over the player's own material masks.
// Coordinates below use the original 512px UV sheet. The two flanks run in
// opposite directions. The normal and arcade models share the same exterior.
internal static class ImprezaLivery {
    const int Yellow=0xffee18, Light=0xf8fbff, Dark=0x071637, Carbon=0x171d24;
    static int Clip(int n){return Math.Max(0,Math.Min(255,n));}
    static int Rgb(int r,int g,int b){return (Clip(r)<<16)|(Clip(g)<<8)|Clip(b);}
    static bool Box(double x,double y,int l,int t,int r,int b){
        return x>=l && x<r && y>=t && y<b;
    }
    // A compact slanted race alphabet, independent of installed fonts.
    static readonly Dictionary<char,string> Letters=new Dictionary<char,string>{
        {'S',"7F80807F0101FE"}, {'U',"8181818181817E"}, {'B',"FE8181FE8181FE"},
        {'A',"3C428181FF8181"}, {'R',"FE8181FE888482"}, {'W',"8181819999A542"},
        {'X',"81422418244281"}, {'T',"FF181818181818"}, {'I',"7E18181818187E"},
        {'L',"808080808080FF"}, {'Y',"81422418181818"}, {'0',"7E81818181817E"},
        {'4',"060E162646FF06"}, {'1',"1838781818187E"}, {'C',"7E81808080817E"},
        {'E',"FF8080FC8080FF"}, {'M',"81C3A599818181"}, {'O',"7E81818181817E"},
        {'P',"FE8181FE808080"}, {'G',"7E81808F81817E"}, {'N',"81C1A191898583"},
        {'D',"FC8281818182FC"}, {'V',"81814242242418"}, {' ',"00000000000000"}
    };
    static readonly Dictionary<char,byte[]> Glyphs=GlyphTable();
    static Dictionary<char,byte[]> GlyphTable(){
        var table=new Dictionary<char,byte[]>();
        foreach(var pair in Letters){
            var rows=new byte[7];
            for(int j=0;j<7;j++) rows[j]=Convert.ToByte(pair.Value.Substring(2*j,2),16);
            table.Add(pair.Key,rows);
        }
        return table;
    }
    static bool Word(double x,double y,int w,int h,string text){
        if(y<0 || y>=h || x<0 || x>=w)return false;
        int line=(int)(7*y/h), col=(int)(x*10*text.Length/w);
        return (Glyphs[text[col/10]][line] & (128>>(col%10)))!=0;
    }
    static bool Star(double x,double y,double w,double h){
        x=Math.Abs(x)/w;y=Math.Abs(y)/h;
        return Math.Max(x,y)+2.3*Math.Min(x,y)<1;
    }
    static bool Stars(double x,double y){
        return Star(x-24,y-12,23,11) || Star(x-55,y-7,10,5) ||
               Star(x-79,y-4,9,4) || Star(x-70,y-15,11,5) ||
               Star(x-46,y-20,10,4) || Star(x-91,y-13,8,4);
    }
    // The three tapered stripes stop short of the rear glass. At the front,
    // a pair of ellipses sweep around the six stars towards the race number.
    static bool SideMark(double x,double y){
        if(x<94 || x>248 || y<289 || y>331)return false;
        double u=x-94,v=y-289;
        double outer=(y-311)/22, inner=(y-309.2-0.024*u)/20.2;
        if(u*u/(154*154)+outer*outer<1 && u*u/(134*134)+inner*inner>1 &&
           (y<311 || x>183+0.65*(330-y)))return true;
        double a=v-2.5-0.00075*u*u;
        double b=v-5.5-0.00155*u*u;
        if(a>0 && a<0.038*u && u+2*a<80)return true;
        if(b>0 && b<0.058*u && u+2*b<54)return true;
        return Star(x-199,y-312,22,10) || Star(x-174,y-305,9,4) ||
               Star(x-151,y-307,8,4) || Star(x-165,y-313,8,4) ||
               Star(x-180,y-321,9,4) || Star(x-160,y-322,8,4);
    }
    // Wide, rounded capitals for the rocker panel, clear of the arch seam.
    static bool SideTitle(double x,double y){
        if(y<0 || y>=8 || x<0 || x>=72)return false;
        int letter=(int)(x/12);
        double u=x-12*letter;
        if(u>=11)return false;
        double dx=Math.Abs(u-5.5), dy=Math.Abs(y-4);
        switch(letter){
        case 0: // S
            return (y<1.6 || y>6.4 || dy<0.8 || (y<4 ? u<2.6 : u>8.4)) &&
                   dx+dy<8.5 && (dy>1.6 || dx<4.6 || (y<4 ? u<4 : u>7));
        case 1:case 5: // U
            return (y>6.3 || dx>3) && dx+Math.Max(0,y-6)<6.45;
        case 2:case 4: // B and R
            if(u<2.4)return true;
            if(y>4.8 && letter==4)return u>8.5 && u<11;
            return (y<1.6 || y>6.4 || dy<0.8 || u>8.5) && u+Math.Abs(y%4-2)<12.1;
        default: // A
            return dx<1.45+0.535*y && (dx>0.53*y-1.25 || (y>4.8 && y<6.2));
        }
    }
    static int FlankSample(double x,double y,int paint,bool other){
        if(x<251 && y>=289 && y<334){
            if(SideMark(x,y))return Rgb(255,235-(int)((y-289)*0.45),34);
            if(SideMark(x-0.8,y-1.1))return Dark;
        }
        double u=other?308-x:x-254;
        if(u>=0 && u<54 && y>=294 && y<345){
            if(y<295 || y>344 || u<1 || u>53)return Dark;
            if(y<305)return Word(u-6,y-297,44,6,"RALLY")?Light:0x142954;
            if(y>338)return Word(u-3,y-339,49,4,"SUBARU")?Dark:Yellow;
            if((y<335 && y>308 && u>=24 && u<31) || (y>=308 && y<317 && u>=17 && u<25 && u+y>333))
                return 0x10151c;
            return Rgb(255-(int)(y-303),255-(int)(y-303),255-(int)(y-303));
        }
        if(x>=177 && x<249 && y>=332 && y<347){
            double k=other?249-x:x-177;
            if(SideTitle(k,y-332) || Word(k,y-342,73,5,"WORLD RALLY TEAM"))return 0xffde27;
        }
        if(x>310 && x<333 && y>=294 && y<319){
            double k=other?333-x:x-310;
            if(y<301)return Word(k-1,y-295,22,5,"STI")?Light:0xd01746;
            if(Word(k-1,y-303,22,5,"WRX") || Word(k-1,y-310,22,5,"AWD"))return Yellow;
        }
        return paint;
    }
    // The thin tails and lettering can cross a pixel at shallow angles.
    static int Flank(double x,double y,int paint,bool other){
        if(y<288 || y>347 || x<93 || x>335)return paint;
        int r=0,g=0,b=0;
        for(int i=-1;i<=1;i+=2)for(int j=-1;j<=1;j+=2){
            int c=FlankSample(x+0.125*i,y+0.125*j,paint,other);
            r+=c>>16;g+=(c>>8)&255;b+=c&255;
        }
        return Rgb((r+2)/4,(g+2)/4,(b+2)/4);
    }
    // Front elevation of the WRC unit, in a 178 by 116 design grid.
    // The gasket wraps the lower edge of the inboard projector, while the
    // fluted reflector has an almost flat base. Paint both sides from one
    // unused area of the exterior sheet, separate from the mirrors and wings.
    static int Silver(double n){
        int l=(int)n;
        return Rgb(l-3,l,l+6);
    }
    static double Radius(double x,double y){return Math.Sqrt(x*x+y*y);}
    static int Lamp(double x,double y){
        double u=x-42,v=y-73, r=Radius(u,v);
        double brow=2+.00165*(x-148)*(x-148)+.059*(148-x);
        double top=y-brow, outer=172+.060*y-x;
        double baseLine=105-.057*(x-72)-.007*Math.Max(0,x-147)*Math.Max(0,x-147)-y;
        double corner=22-Radius(Math.Max(0,x-151),Math.Max(0,23-y));
        double edge=Math.Min(Math.Min(top,outer),Math.Min(baseLine,corner));
        // Round the inner end into the sloping top and the short bottom ledge.
        edge=Math.Max(41-r,Math.Min(edge,x-34));
        if(edge<0)return edge> -2 ? 0x091539 : (y<62?0x0648ca:0x04359d);
        if(edge<3)return 0x0b111c;
        if(edge<5)return Silver(top<6?110:52);
        if(edge<7)return Silver(outer<8?208:158);
        double shine=16*Math.Sin(.62*x+.05*y)+13*Math.Cos(.48*y);
        double c=79+shine+Math.Min(45,.46*y);
        if(top<15)c=80+9*(top-7)+shine;
        if(outer<16)c=120+35*Math.Cos(outer*1.12)+shine;
        if(baseLine<11)c=68+shine;
        // Small upper parking light and the amber turn signal above the two bowls.
        double pilot=Radius(x-145,y-24);
        if(pilot<15){
            if(pilot>13)return Silver(55);
            if(pilot>11)return Silver(232);
            return Silver(157+53*Math.Cos(x*.96)+39*Math.Cos(y*.84)+19*Math.Sin(pilot)+1.4*(y-24));
        }
        double a=x-113,b=y-66, bowl=Radius(a,b);
        if(top>7 && x>46 && x<94 && r>37 && bowl>43 && y>19+.022*(x-76)*(x-76) && y<55){
            double bulb=Radius(x-72,y-34);
            double glint=36*Math.Cos(.83*x+.27*y)+18*Math.Sin(.6*y)+shine;
            if(bulb<4)return 0x7d4231;
            if(bulb<6)return 0xd98848;
            return Rgb((int)(158+glint),(int)(82+glint*.81),(int)(49+glint*.57));
        }
        // Large clear reflector. Its vertical facets change slope below the bulb.
        if(bowl<43 && baseLine>10){
            double flute=a*(1+.00022*b*b)+.038*b+1.6*Math.Floor((b+.004*a*a)/10);
            double rib=Math.Cos(flute*.82);
            double caustic=Math.Max(0,Math.Cos(flute*1.64+.16*b));
            c=123+68*rib+45*caustic+39*Math.Sin(.29*b+.004*a*a);
            if(b>3)c+=45+23*Math.Cos(b*.55);
            if(b>20)c=176+shine+33*Math.Cos(.9*flute);
            if(bowl>34)c=146+47*Math.Cos(bowl*1.32)+28*caustic;
            if(bowl>39)c=64+14*shine/6;
            if(bowl<11)c=94+42*Math.Cos(bowl*.65)+shine;
            if(bowl<5 || (Math.Abs(b-5)<1 && Math.Abs(a)<25))c=245;
        }
        // Deep circular inner optic, stepped chrome surround and catchlights.
        if(r<34){
            double theta=Math.Atan2(v,u);
            double chrome=36*Math.Cos(theta*6)+22*Math.Sin(theta*11);
            c=158+chrome+36*Math.Sin(r*.49+theta)-.8*v;
            if(r>31)c=76+chrome*.5;
            else if(r>29)c=200+chrome;
            else if(r<26 && r>20)c=112+chrome+1.6*v;
            else if(r<18)c=220+chrome*.7;
            if(r<16)c=107+1.6*v+1.7*r+chrome+33*Math.Sin(r*.9+theta);
            if(r<8)c=61+3*v+14*Math.Cos(r);
            if(r<4)c=172+shine;
            if(v>17 && r<27)c+=37;
            if(v>24 && r<32)return Rgb((int)c+10,(int)c,(int)c-14);
            if(Radius(u+5,v+6)<3.2 || Radius(u-8,v-1)<1.9)c=244;
        }
        // Narrow reflection along the top of the clear cover.
        if(top>7 && top<9 && x>82)c+=58;
        double tint=10*Math.Sin(.18*x+.12*y)+6*Math.Cos(.33*y);
        return Rgb((int)(c-tint),(int)c,(int)(c+tint+5));
    }
    static int Glass(double x,double y){
        int red=0,green=0,blue=0;
        // Supersample the thin chrome rings and reflector flutes before mip filtering.
        for(int j=0;j<3;j++)for(int i=0;i<3;i++){
            int c=Lamp((x-13+(i-1)/6.0)/(.00210*173),(y-362+(j-1)/6.0)/(.00196*108));
            red+=c>>16;green+=(c>>8)&255;blue+=c&255;
        }
        return Rgb((red+4)/9,(green+4)/9,(blue+4)/9);
    }
    static int Paint(double x,double y,int rgb){
        if(Box(x,y,9,358,84,392))return Glass(x,y);
        if(Box(x,y,480,7,486,13))return Carbon;
        if(y>=360){
            // A separate UV island runs along the rear wing.
            if(Box(x,y,88,454,328,464))
                return Word(x-112,y-455,194,8,"SUBARU WORLD RALLY TEAM")?Yellow:0x07277c;
            return rgb;
        }
        int r=rgb>>16,g=(rgb>>8)&255,b=rgb&255;
        bool blue=b>r+15 && b>g+15;
        int paint=blue ? Rgb(4+r/2+g/9,12+(g*5+b*2)/7,14+b*12/10):rgb;
        // The rear quarter-window triangles on both flanks sample this
        // small black trim swatch beside the front fender decal.
        if(Box(x,y,306,285,316,293))return rgb;
        bool other=y<179;
        double side=other?359-y:y;
        if(side>275 && side<358 && x>=74 && x<357){
            // Remove the old Australian door panel and side graphics only
            // inside their painted islands, preserving wheel wells and trim.
            // Follow each mesh's beltline rather than ending the rear
            // window in a rectangular step above the leading stripe.
            double sill=(other?283.0:285.0)+0.029*(x-126);
            int shade=(int)(side-289);
            int enamel=Rgb(5,68-shade,202-2*shade);
            if(x>121 && x<308 && side>=sill && side<294){
                if(side<288)return enamel;
                paint=enamel;
            }
            if(x>=308 && x<335 && side>=293 && side<325)paint=enamel;
            if(x>=335 && side>=294 && side<306){
                double k=(other?357-x:x-335)+0.16*(side-300);
                if(Word(k,side-296,22,7,"PIAA") || Word(k-0.4,side-296,22,7,"PIAA"))return Yellow;
                return Rgb(6,76-2*shade,210-2*shade);
            }
            if((side>=288 && x>92 && x<254 && side<348 &&
                (x>149 || side<309 || blue)) ||
               (x>82 && x<132 && side>=281 && side<297 && (side>=285 || x<121)))
                paint=enamel;
            if((x>149 || side<310 || blue) && (side>=288 || x<125))
                return Flank(x,side,paint,other);
        }
        // Co-driver and driver windows, two sun strips and the roof number.
        if(x>132 && x<198 && side>=255 && side<288 && x>130+(285-side)*0.9){
            double u=other?199-x:x-141;
            if(Word(u-10,side-265,40,6,"SOLBERG") || Word(u-10,side-275,32,6,"MILLS"))return Light;
            if(u>2 && u<8 && side>=265 && side<270)return (side<267 || side>268)?0xd6283e:0xf9fcff;
            if(u>2 && u<8 && side>=275 && side<280)return (side<277 || side>278)?Dark:0xf9fcff;
            return 0x151515;
        }
        if(Box(x,y,151,129,162,228) || Box(x,y,264,126,274,231))
            return (x<170?Word(y-136,159-x,86,6,"SUBARU"):Word(222-y,x-266,86,6,"SUBARU"))?Light:Dark;
        if(Box(x,y,187,154,239,204)){
            double u=y-154,v=239-x;
            if(v<7)return Word(u-6,v-1,39,5,"RALLY")?Light:Dark;
            if(v>45)return Yellow;
            return (u>=22 && u<29 && v>=12 && v<41 || u>=15 && u<23 && v>=12 && v<21 && u+v>33)?Dark:Light;
        }
        // Bonnet and trunk. Keep the recessed grille, tail lights, plates
        // and bumper hardware in their original UV regions.
        if(Box(x,y,402,131,426,228)){
            if(Word(226-y,x-407,92,11,"SUBARU") || Word(226.65-y,x-407.25,92,11,"SUBARU"))return Yellow;
            return 0x0644c7;
        }
        if(Box(x,y,355,137,401,221) && blue){
            double a=(y-179)/40.0,c=(x-379)/16.0;
            if(Stars((y-145)*1.48,(389-x)*1.15) || (a*a+c*c<1 && a*a+c*c>0.78))return Yellow;
        }
        if(Box(x,y,50,143,86,216)){
            if(Word(y-144,82-x,71,9,"SUBARU"))return Yellow;
            if(Box(x,y,55,167,66,192))return Word(y-168,64-x,24,7,"STI")?Light:0xc60840;
            return 0x0738aa;
        }
        if(Box(x,y,30,135,44,225))return Word(y-139,40-x,82,6,"SUBARU")?Light:0x052a83;
        if(Box(x,y,469,135,480,233))return Word(230-y,x-470,82,6,"SUBARU")?Light:0x052a83;
        if(Box(x,y,1,1,14,68))return Word(y-5,11-x,59,8,"04 STI")?Dark:Yellow;
        // Smooth the narrow painted returns between the grille and new gasket.
        double ey=other?y:378-y;
        if(blue && x>442 && x<464 && ey>115 && ey<136){
            int depth=(int)(x-442);
            return Rgb(5,79-depth,211-depth);
        }
        // Keep the mirror backing dark. Its UVs were inside the old light mask.
        if(Box(x,y,444,262,453,269))return 0x111827;
        // Recesses behind the lenses use a small strip of the donor's light.
        if(Box(x,y,433,96,446,106))return 0x242831;
        return paint;
    }

    static byte[] Body(byte[] source){
        var b=BuildTextures.Transform(source,"finish_sti04");
        const int size=1024;
        for(int y=0;y<size;y++)for(int x=0;x<size;x++){
            int p=24+4*(size*y+x), rgb=b[p]|(b[p+1]<<8)|(b[p+2]<<16);
            int c=Paint((x+0.5)/2,(y+0.5)/2,rgb);
            b[p]=(byte)c;b[p+1]=(byte)(c>>8);b[p+2]=(byte)(c>>16);
        }
        // Filter all sizes, including the 1px mip. Keep each authored
        // alpha level for the headlights, windows and reflection masks.
        int from=24;
        for(int n=size;n>1;n/=2){
            int to=from+n*n*4;
            for(int y=0;y<n/2;y++)for(int x=0;x<n/2;x++){
                int p=from+8*(y*n+x),q=to+4*(y*(n/2)+x);
                for(int k=0;k<3;k++,p++)
                    b[q+k]=(byte)((b[p]+b[p+4]+b[p+n*4]+b[p+n*4+4]+2)/4);
            }
            from=to;
        }
        return b;
    }
    static byte[] Wheel(byte[] source){
        var b=BuildTextures.Transform(source,"finish_sti04");
        int type=b[19]-48, p=24;
        for(int scale=256;scale>=1;scale/=2){
            int n=Math.Max(4,scale); // Each of the last two mips is one full DXT block.
            byte[] pixels=DxtCodec.Decode(b,p,n,n,type);
            for(int i=0;i<pixels.Length;i+=4){
                int r=pixels[i+2],g=pixels[i+1],blue=pixels[i];
                if(r<42 || g<blue+5 || r<blue+15)continue;
                pixels[i+2]=(byte)Clip(18+r*5/4);
                pixels[i+1]=(byte)Clip(6+g*6/5);
                pixels[i]=(byte)Clip(blue*4/5);
            }
            byte[] packed=DxtCodec.Encode(pixels,n,n,type);
            Buffer.BlockCopy(packed,0,b,p,packed.Length);p+=packed.Length;
        }
        return b;
    }
    internal static byte[] PaintArchive(byte[] mesh,bool arcade){
        var a=new RcxArchive(mesh);
        var changes=new Dictionary<int,byte[]>();
        int body=arcade?2:3, wheel=arcade?3:8;
        changes.Add(body,Body(a.Read(body)));
        changes.Add(wheel,Wheel(a.Read(wheel)));
        changes.Add(wheel+1,Wheel(a.Read(wheel+1)));
        return a.Build(changes);
    }
}
