using System;
using System.Collections.Generic;

// Fastback cabin. All coordinates, including the two steering pivots,
// are in car space. The original skeleton supplies the hand animation.
internal static partial class MustangMesh {
    static V DriverView(string name,byte[] cameras,int p){
        bool left=name=="driver 01";
        double angle=(left?10.4:8.2)*Math.PI/180;
        // The middle and last basis vectors give the look and up directions.
        P(0,-Math.Sin(angle),-Math.Cos(angle)).Save(cameras,p+556);
        P(0, Math.Cos(angle),-Math.Sin(angle)).Save(cameras,p+572);
        Write(cameras,p+604,(float)((left?83:71)*Math.PI/180));
        return left?P(.246,1.078,.213):P(0,1.118,.394);
    }

    // The seat section rolls over both outside bolsters, then turns back
    // around the shell. Contrast piping follows the pleated vinyl insert.
    static void Seat(Part part,int side,bool simple){
        double center=side*.291;
        double[] x=simple?new[]{-.226,-.16,.16,.226}:new[]{-.226,-.205,-.159,-.152,-.128,0,.128,.152,.159,.205,.226};
        int[] tones=simple?new[]{Black,Shadow,Black}:new[]{Black,Shadow,Steel,Black,Shadow,Shadow,Black,Steel,Shadow,Black};
        V[] prev=null;
        foreach(double[] section in new[]{
            new[]{-.137,.365,.90,.00}, new[]{-.141,.432,.97,.028},
            new[]{-.105,.464,1,.028}, new[]{.331,.408,1,.013},
            new[]{.34,.499,1,.017}, new[]{.372,.744,.99,.048},
            new[]{.413,.942,.94,.037},new[]{.441,1.042,.84,.017},
            new[]{.48,1.061,.72,.0},new[]{.537,1.033,.74,.0},
            new[]{.548,.931,.92,.0},new[]{.474,.355,.99,.0},
        }){
            V[] r=new V[x.Length];
            bool seat=section[0]<.34;
            for(int j=0;j<x.Length;j++){
                double pad=simple?0:section[3]*(j==0 || j==10?0:j==1 || j==9?.98:j==2 || j==8?.68:j==3 || j==7?.54:0);
                r[j]=P(center+x[j]*section[2],section[1]+(seat?pad:0),section[0]-(seat?0:pad));
            }
            if(prev!=null){
                V n=section[0]>.53 || section[1]==.355?Back:section[0]>=.48?Up:seat?Up+Front*.2:Front+Up*.2;
                for(int j=0;j<tones.Length;j++)
                    Q(part,n,prev[j],prev[j+1],r[j],r[j+1],section[0]>.53 || section[1]==.355?Black:tones[j]);
            }
            prev=r;
        }
        foreach(int s in Both){
            V n=P(s,0,0);
            Q(part,n,P(center+s*.223,.355,-.132),P(center+s*.223,.355,.474),
                     P(center+s*.226,.431,-.117),P(center+s*.226,.414,.467),Black);
            Q(part,n,P(center+s*.226,.409,.344),P(center+s*.225,.36,.474),
                     P(center+s*.224,.744,.393),P(center+s*.216,.744,.519),Black);
            Q(part,n,P(center+s*.224,.744,.393),P(center+s*.216,.744,.519),
                     P(center+s*.19,1.042,.448),P(center+s*.168,1.035,.535),Shadow);
        }
        if(!simple)for(int j=-3;j<=3;j++){
            double t=center+j*.034;
            V a=P(t,.513,.338),b=P(t,.743,.37),c=P(t,.942,.411),width=P(.004,0,0);
            Q(part,Front,a,b,a+width,b+width,Black);
            Q(part,Front,b,c,b+width,c+width,Black);
        }
    }

    static void CabinSide(Part part,int s,bool simple){
        V side=P(-s,0,0);
        // Package tray and folding rear bench.
        V[] last=null;
        foreach(double[] p in new[]{
            new[]{.64,.286,.605},new[]{.64,.463,.605},new[]{.697,.492,.605},
            new[]{1.039,.475,.61},new[]{1.167,.944,.592},new[]{1.217,.973,.563},
            new[]{1.272,.949,.565},new[]{1.353,.855,.699},new[]{1.89,.903,.738}}){
            V[] r={P(0,p[1],p[0]),P(.133*s,p[1],p[0]),P(s*.52,p[1],p[0]),P(s*p[2],p[1]-.018,p[0])};
            if(last!=null)for(int i=1;i<4;i++)
                Q(part,Up+Front*.4,last[i-1],last[i],r[i-1],r[i],i==2 && p[0]<=1.22?Shadow:Black);
            last=r;
        }
        Q(part,side,P(s*.732,.222,-.655),P(s*.732,.222,1.357),P(s*.732,.903,-.655),P(s*.732,.928,1.357),Black);
        Q(part,side,P(s*.724,.422,-.558),P(s*.724,.422,.519),P(s*.724,.803,-.558),P(s*.724,.803,.519),Shadow);
        Q(part,side,P(s*.72,.798,-.558),P(s*.72,.798,.519),P(s*.72,.811,-.558),P(s*.72,.811,.519),Steel);
        Q(part,Up,P(s*.732,.897,-.625),P(s*.732,.897,.621),P(s*.76,.901,-.625),P(s*.76,.901,.621),Black);
        if(simple)return;
        // Window crank, recessed pull and padded elbow rest.
        Q(part,side,P(s*.719,.661,-.414),P(s*.719,.617,-.336),P(s*.719,.682,-.414),P(s*.719,.638,-.336),Silver);
        Q(part,side,P(s*.717,.72,-.019),P(s*.717,.72,.131),P(s*.717,.74,-.019),P(s*.717,.74,.131),Silver);
        Q(part,Up,P(s*.718,.616,-.125),P(s*.718,.616,.251),P(s*.663,.616,-.11),P(s*.663,.616,.241),Shadow);
        Q(part,side,P(s*.663,.616,-.11),P(s*.663,.616,.241),P(s*.671,.569,-.109),P(s*.671,.569,.239),Black);
    }

    // Interior atlas uses half-size texel coordinates.
    static Point TrimUV(V p,double u,double v){return new Point(p,u*2,v*2);}
    static Point PaintTrim(V p,int index){return TrimUV(p,272+32*(index%8),448+32*(index/8));}
    static void Trim(Part part,V n,V a,V b,V c,V d,int color){
        part.Quad(n,PaintTrim(a,color),PaintTrim(b,color),PaintTrim(c,color),PaintTrim(d,color),Part.Matte);
    }
    static void Panel(Part part,V n,V a,V b,V c,V d,double x,double y,double w,double h){
        part.Quad(n,TrimUV(a,x,y),TrimUV(b,x+w,y),TrimUV(c,x,y+h),TrimUV(d,x+w,y+h),Part.Matte);
    }
    // Textured circular faces with a raised bezel and matching cylindrical skirt.
    static void Dial(Part part,V center,V right,V top,double radius,double depth,int steps,
                     int rim,int face,double u=0,double v=0,double w=0){
        V normal=V.Cross(right,top).Unit();
        V prev=new V();
        for(int i=0;i<=steps;i++){
            double a=2*Math.PI*i/steps;
            V edge=right*Math.Cos(a)+top*Math.Sin(a);
            if(i!=0){
                V x=center+prev*radius,y=center+edge*radius;
                Trim(part,prev+edge,x,y,x-normal*depth,y-normal*depth,rim);
            }
            prev=edge;
        }
        Point l=new Point(),r=new Point();
        for(int i=0;i<steps/2;i++){
            double a=Math.PI*(i+.5)/(steps/2),x=Math.Sin(a),y=Math.Cos(a);
            V a1=center+top*(y*radius)-right*(x*radius),b1=center+top*(y*radius)+right*(x*radius);
            Point ll=w>0?TrimUV(a1,u-x*w,v-y*w):PaintTrim(a1,face);
            Point rr=w>0?TrimUV(b1,u+x*w,v-y*w):PaintTrim(b1,face);
            if(i!=0)part.Quad(normal,l,r,ll,rr,Part.Matte);
            l=ll;r=rr;
        }
    }
    // Charcoal, black, pewter, chrome, ivory, dark and light walnut.
    const int Pad=0,Ink=1,Pewter=2,Chrome=3,Bone=4,Nut=5,Oak=6,Satin=7;

    static void Steering(Part part,bool cabin){
        V center=cabin?P(.246063,.732753,-.311192):P(.248683,.734651,-.305272);
        V right=P(-1,0,0),top=cabin?P(0,.936672,-.350207):P(0,.939693,-.342020);
        V axis=V.Cross(right,top);
        int steps=cabin?32:16;
        // The rim sits at the same rake and radius as the animated hands.
        V[] last=null;
        for(int j=0;j<=steps;j++){
            double t=2*Math.PI*j/steps;
            V spoke=right*Math.Cos(t)+top*Math.Sin(t);
            V[] row={center+spoke*.188,center+spoke*.194+axis*.013,center+spoke*.208+axis*.014,
                     center+spoke*.218,center+spoke*.212-axis*.012,center+spoke*.19-axis*.012,center+spoke*.188};
            if(last!=null){
                for(int k=0;k<6;k++){
                    V n=k==0?axis-spoke:k==1?axis:k==2?axis+spoke:k==3?spoke-axis:k==4?axis*(-1):spoke*(-1);
                    if(k==1)Panel(part,n,last[k],row[k],last[k+1],row[k+1],258+(j%4)*59,282,59,16);
                    else Trim(part,n,last[k],row[k],last[k+1],row[k+1],k==2?Oak:Nut);
                }
            }
            last=row;
        }
        for(int j=0;j<3;j++){
            double a=Math.PI*(.032+j*.468);
            if(j==1)a=-Math.PI*.5;
            V radial=right*Math.Cos(a)+top*Math.Sin(a),across=right*(-Math.Sin(a))+top*Math.Cos(a);
            V a1=center+radial*.036+axis*.016,b1=center+radial*.199+axis*.008;
            Panel(part,axis,a1-across*.026,b1-across*.017,a1+across*.026,b1+across*.017,259,303,240,30);
            Trim(part,axis*(-1),a1-across*.026,b1-across*.017,a1+across*.026,b1+across*.017,Pewter);
        }
        Dial(part,center+axis*.036,right,top,.048,.118,cabin?20:10,Satin,Ink,432,205,61);
    }
    static void Dashboard(Part part){
        V right=P(-1,0,0),n=Back;
        // The pad arches above both the speedometer and the glovebox.
        V[] prev=null;
        foreach(double x in new[]{.732,.641,.532,.462,.255,.114,.051,-.051,-.114,-.255,-.462,-.532,-.641,-.732}){
            double h=.866+.039*Math.Max(0,1-Math.Abs(Math.Abs(x)-.306)*3.65);
            V[] r={P(x,.933-.022*Math.Abs(x)/.732,-.642),P(x,h,-.506),P(x,h-.012,-.458),
                   P(x,h-.036,-.452),P(x,h-.039,-.48),P(x,.683,-.49),
                   P(x,.669,-.481),P(x,.655,-.487),P(x,.62,-.51),P(x,.601,-.615)};
            if(prev!=null){
                int[] tones={Pad,Pad,Satin,Ink,Ink,Chrome,Pewter,Pad,Ink};
                for(int j=0;j<tones.Length;j++)
                    Trim(part,j<2?Up:j>7?Up*(-1):Back,prev[j],r[j],prev[j+1],r[j+1],tones[j]);
            }
            prev=r;
        }
        // Wide sweeping dial with fuel and water gauges at either end.
        Panel(part,n,P(.545,.854,-.457),P(.077,.854,-.457),P(.545,.712,-.465),P(.077,.712,-.465),
              4,4,504,128);
        Panel(part,n,P(-.077,.842,-.462),P(-.583,.842,-.462),P(-.077,.702,-.47),P(-.583,.702,-.47),
              259,344,248,77);
        // Radio face, chrome knobs, lower heater grille and the key barrel.
        Panel(part,n,P(.074,.828,-.451),P(-.074,.828,-.451),P(.074,.746,-.451),P(-.074,.746,-.451),
              137,148,212,103);
        for(int i=0;i<4;i++){
            double h=.734-i*.014;
            Trim(part,n,P(.068,h,-.463),P(-.068,h,-.463),P(.068,h-.005,-.463),P(-.068,h-.005,-.463),Pewter);
        }
        foreach(int s in Both){
            Dial(part,P(.062*s,.788,-.43),right,Up,.012,.026,10,Chrome,Ink);
            Dial(part,P(.615*s,.754,-.454),right,Up,.032,.037,12,Pewter,Ink);
        }
        Dial(part,P(.135,.661,-.441),right,Up,.017,.05,12,Chrome,Satin);
        // Black dash-top tach pod, close to the transmission tunnel.
        Dial(part,P(.032,.909,-.434),right,Up,.06,.118,20,Pad,Ink,67,204,60);
        // Drilled pedals below the angled firewall.
        Trim(part,n,P(.723,.673,-.612),P(-.723,.673,-.612),P(.723,.239,-.726),P(-.723,.239,-.726),Ink);
        foreach(double x in new[]{.383,.26,.138}){
            double w=x<.2?.026:.038;
            Trim(part,n,P(x+.009,.604,-.605),P(x-.009,.604,-.605),P(x+.01,.383,-.546),P(x-.01,.383,-.546),Pewter);
            Trim(part,n,P(x+w,.428,-.53),P(x-w,.428,-.53),P(x+w,.338,-.535),P(x-w,.338,-.535),Satin);
            for(int k=0;k<4;k++){
                double h=.42-k*.021;
                Trim(part,n,P(x+w,h,-.528),P(x-w,h,-.528),P(x+w,h-.011,-.528),P(x-w,h-.011,-.528),Ink);
            }
        }
        // Polished stick and white shift knob above a folding rubber boot.
        for(int j=0;j<3;j++){
            double r=.074-j*.014,h=.389+j*.018;
            Trim(part,n,P(r,h,-.104+r),P(-r,h,-.104+r),P(r-.014,h+.018,-.118+r),P(.014-r,h+.018,-.118+r),j==0?Chrome:Satin);
            Trim(part,Up,P(r,h+.018,-.118+r),P(-r,h+.018,-.118+r),P(r,h+.018,-.104-r),P(-r,h+.018,-.104-r),Ink);
        }
        V stick=P(0,.445,-.108),knob=P(.043,.61,.006);
        Trim(part,n,stick,stick+right*.014,knob,knob+right*.014,Chrome);
        Trim(part,right,stick,stick+Front*.014,knob,knob+Front*.014,Pewter);
        Dial(part,knob,right,Up,.032,.046,10,Bone,Bone);
    }

    // The chase camera hides the cockpit mesh. Keep a light, closed shell
    // in the exterior draw too, or the road shows through the rear glass.
    static void ExteriorCabin(Part body,int s){
        double x=.291*s;
        // The back covers sit just behind the upholstered seat shells.
        V[] last=null;
        foreach(double[] section in new[]{
            new[]{.332,.482,.225},new[]{.887,.551,.214},new[]{.982,.555,.192},
            new[]{1.045,.534,.168},new[]{1.068,.484,.154},new[]{1.047,.438,.181},
            new[]{.935,.418,.206},new[]{.46,.337,.222}}){
            double h=section[0],z=section[1],w=section[2];
            V[] r=new V[6];
            double d=h>1.04?0:z>.48?-.012:.012;
            r[0]=P(x-w,h,z+d);r[1]=P(x-w*.925,h,z);
            r[2]=P(x-w*.86,h,z);r[3]=P(x+w*.86,h,z);
            r[4]=P(x+w*.925,h,z);r[5]=P(x+w,h,z+d);
            if(last!=null)for(int j=0;j<5;j++){
                V n=h>=1.04?Up:z>.48?Back:Front;
                Q(body,n,last[j],last[j+1],r[j],r[j+1],j==1 || j==3?Shadow:Black);
            }
            last=r;
        }
        foreach(int side in Both){
            V n=P(side,0,0);
            V a=P(x+side*.225,.332,.470),b=P(x+side*.222,.46,.349);
            V c=P(x+side*.214,.887,.539),d=P(x+side*.206,.935,.430);
            V e=P(x+side*.192,.982,.543),f=P(x+side*.181,1.047,.438);
            V g=P(x+side*.168,1.045,.534),h=P(x+side*.154,1.068,.484);
            Q(body,n,a,b,c,d,Black);
            Q(body,n,c,d,e,f,Black);
            Q(body,n,e,f,g,h,Shadow);
        }
        Q(body,Up,P(0,.255,-.67),P(s*.752,.255,-.67),P(0,.255,1.51),P(s*.752,.255,1.51),Black);
        // Seal the footwell below the scuttle, also visible between the seats.
        Q(body,Back,P(0,.248,-.656),P(.74*s,.248,-.656),P(0,.899,-.656),P(.74*s,.899,-.656),Black);
        Q(body,P(-s,0,0),P(s*.735,.25,-.67),P(s*.735,.25,1.62),P(s*.735,.899,-.67),P(s*.735,.922,1.62),Black);
        Q(body,Up,P(s*.735,.899,-.653),P(s*.758,.904,-.653),P(s*.735,.922,1.62),P(s*.758,.938,1.62),Black);
        Q(body,Up,P(0,.877,-.673),P(s*.726,.877,-.673),P(0,.845,-.497),P(s*.726,.845,-.497),Black);
        V[] prev=null;
        foreach(double[] row in new[]{new[]{.648,.428},new[]{1.03,.451},new[]{1.18,.93},
                                      new[]{1.22,.963},new[]{1.36,.868},new[]{1.85,.913}}){
            V[] r={P(0,row[1],row[0]),P(s*.56,row[1],row[0]),P(s*.739,row[1]-.021,row[0])};
            if(prev!=null){
                Q(body,Up,prev[0],prev[1],r[0],r[1],row[0]==1.22?Shadow:Black);
                Q(body,Up,prev[1],prev[2],r[1],r[2],Black);
            }
            prev=r;
        }
    }

    static void MustangInterior(Dictionary<string,Part> parts,Part inside,bool arcade){
        foreach(int s in Both){
            if(!arcade)ExteriorCabin(parts["body"],s);
            Seat(inside,s,arcade);
            CabinSide(inside,s,arcade);
            Q(inside,Up,P(0,.235,-.706),P(s*.732,.235,-.706),P(0,.235,1.39),P(s*.732,.235,1.39),Black);
            Q(inside,P(s,0,0),P(s*.116,.238,-.621),P(s*.116,.238,.636),P(s*.083,.389,-.621),P(s*.083,.389,.636),Black);
            Q(inside,Up,P(0,.389,-.621),P(0,.389,.636),P(s*.083,.389,-.621),P(s*.083,.389,.636),Shadow);
            // Low detail pad for exterior cameras, below the detailed dash.
            Q(inside,Up,P(0,.887,-.669),P(s*.724,.887,-.669),P(0,.85,-.511),P(s*.724,.85,-.511),Black);
            Q(inside,Back,P(0,.85,-.511),P(s*.724,.85,-.511),P(0,.638,-.522),P(s*.724,.638,-.522),Shadow);
        }
        if(!arcade){
            Dashboard(parts["dashboard"]=new Part());
            Steering(parts["steering wheel"]=new Part(),false);
            Steering(parts["int steering wheel"]=new Part(),true);
        }
    }

    // Hand-lettered instruments. Avoid system fonts and rendering differences
    // because generated archives must verify identically on every machine.
    static readonly Dictionary<char,string> CabinType=new Dictionary<char,string>{
        {'0',"75557"},{'1',"26227"},{'2',"71747"},{'3',"71717"},{'4',"55711"},
        {'5',"74717"},{'6',"74757"},{'7',"71122"},{'8',"75757"},{'9',"75717"},
        {'A',"25755"},{'E',"74647"},{'F',"74644"},{'M',"57755"},{'P',"75744"},{'H',"55755"},
        {'T',"72222"},{'S',"74717"},{'N',"57775"},{'G',"74557"},{'U',"55557"},{'C',"74447"},
        {'R',"75655"},{' ',"00000"}
    };
    static int Gray(int c){return Math.Max(0,Math.Min(255,c))*0x010101;}
    static void PaintLabel(byte[] tex,int x,int y,int scale,string label,int rgb){
        x-=scale*(2*label.Length-1);
        foreach(char letter in label){
            string grid=CabinType[letter];
            for(int j=0;j<5*scale;j++)for(int i=0;i<3*scale;i++)
                if(((grid[j/scale]-'0') & (4>>(i/scale)))!=0){
                    int q=4*((y+j)*512+x+i);
                    tex[q]=(byte)rgb;tex[q+1]=(byte)(rgb>>8);tex[q+2]=(byte)(rgb>>16);
                }
            x+=4*scale;
        }
    }
    const int Luminous=0xfff4ce,Needle=0xf15329;
    static int RoundGauge(double x,double y,double rad,bool rpm){
        double r=Math.Sqrt(x*x+y*y),a=Math.Atan2(x,-y);
        if(r>rad)return 0x171719;
        if(r>rad-5)return Gray((int)(158-75*y/rad+33*Math.Sin(r*1.6)));
        if(r<5)return 0xb9b4a1;
        if(y<0 && Math.Abs(x+y*(rpm?-.74:.51))<1.8)return Needle;
        if(Math.Abs(a)<(rpm?2.36:1.04) && r>rad-16 && r<rad-8 &&
            Math.Abs(Math.Sin(a*(rpm?28:17)))<.49)return rpm && a>1.47?Needle:Luminous;
        return Gray((int)(24-y*.29));
    }
    static int GaugePixel(int x,int y){
        if(y<136){
            int t=Math.Min(x,511-x);
            double frame=Math.Sqrt(Math.Pow(Math.Max(0,65-t),2)+Math.Pow(y-68,2));
            if(frame>62)return 0x1b1b1c;
            if(frame>56)return Gray((int)(170+55*Math.Sin(.81*frame)-.83*(y-68)));
            if(t<112)return RoundGauge(t-61,y-68,46,false);
            if(y>21 && y<32 && (x-124)%11<2 && x>=124 && x<=390)return Luminous;
            if(y>=32 && y<39 && (x-124)%22<2 && x>=124 && x<=390)return Luminous;
            if(y>18 && y<74 && Math.Abs(x-134-.27*(y-18))<2.4)return Needle;
            if(y>=66 && y<=69 || y>=96 && y<=98)return Gray(125);
            if(y>70 && y<98 && t>=206)return 0x080808;
            return Gray(39-y/6);
        }
        if(y<276){
            if(x<132)return RoundGauge(x-67,y-204,60,true);
            if(x<355){
                int t=Math.Min(x-136,349-x);
                if(y<154 || y>245 || t<5)return Gray(203);
                if(y>210 && t>31 && t%29<21)return Gray(180-(y-210)*3);
                if(y<204 && y>164 && t>23){
                    if(x>=267 && x<272)return Needle;
                    if(y<177 && x%9<2)return Luminous;
                    return 0x251e19;
                }
                return Gray(63-(y-150)/4);
            }
            double d=Math.Sqrt((x-432)*(x-432)+(y-205)*(y-205));
            if(d>45)return Gray((int)(176+56*Math.Sin(.74*d)-.56*(y-205)));
            if(Math.Abs(x-432)<11 && Math.Abs(y-205)<33)return x<428?0xa2221c:x<435?BoneWhite:0x214677;
            if(Math.Abs(y-205)<5 && d<34)return Gray(192);
            return 0x1c1e20;
        }
        if(x<246)return Gray(48+(x+y)%11+(y%43<5?33:0));
        if(y<301)return 0x84401b+Gray((int)(21+11*Math.Sin(y*1.4+x*.03)+8*Math.Cos(x*.21)));
        if(y<340){
            for(int j=0;j<3;j++){
                double d=Math.Sqrt(Math.Pow((x-311-j*64)*.47,2)+Math.Pow(y-318,2));
                if(d<9-j)return 0x17191b;
                if(d<11-j)return Gray(103);
            }
            return Gray(164+(y%6)*5+(y<308?36:0));
        }
        if(y<428){
            if(x<265 || x>500 || y<349 || y>414)return Gray(189);
            return Gray(42+y%4*10);
        }
        return CabinColors[Math.Max(0,x-256)/32];
    }
    const int BoneWhite=0xf4e5cf;
    static readonly int[] CabinColors={0x24262a,0x10111a,0x949491,0xe5e3db,BoneWhite,0x582512,0xb86a32,0x414345};
    static byte[] CabinTexture(byte[] source){
        Require(I(source,8)==512 && I(source,12)==512 && I(source,16)==0x31545844 && I(source,20)==10);
        byte[] raw=new byte[512*512*4];
        for(int y=0;y<512;y++)for(int x=0;x<512;x++){
            int color=GaugePixel(x,y),q=4*(512*y+x);
            raw[q]=(byte)color;raw[q+1]=(byte)(color>>8);raw[q+2]=(byte)(color>>16);raw[q+3]=255;
        }
        for(int i=0;i<=6;i++)PaintLabel(raw,124+44*i,43,3,(i*20).ToString(System.Globalization.CultureInfo.InvariantCulture),Luminous);
        PaintLabel(raw,257,75,3,"001965",Luminous);
        PaintLabel(raw,257,102,2,"MPH",Luminous);
        PaintLabel(raw,61,84,2,"F E",Luminous);
        PaintLabel(raw,451,84,2,"C H",Luminous);
        PaintLabel(raw,67,220,2,"RPM",Luminous);
        PaintLabel(raw,242,183,2,"6 8 10 12 16",Luminous);
        PaintLabel(raw,383,371,4,"MUSTANG",BoneWhite);
        for(int i=0;i<=8;i++){
            double t=(i-4)*Math.PI*3/16;
            PaintLabel(raw,67+(int)(35*Math.Sin(t)),199-(int)(35*Math.Cos(t)),2,((char)('0'+i)).ToString(),Luminous);
        }
        byte[] output=new byte[source.Length];
        Buffer.BlockCopy(source,0,output,0,24);
        int start=24;
        for(int n=512;n>0;n/=2){
            byte[] blocks=DxtCodec.Encode(raw,Math.Max(4,n),Math.Max(4,n),1);
            Buffer.BlockCopy(blocks,0,output,start,blocks.Length);start+=blocks.Length;
            if(n<=4)continue;
            int dest=0;
            for(int y=0;y<n;y+=2)for(int x=0;x<n;x+=2){
                int q=4*(n*y+x);
                for(int j=0;j<4;j++,q++)raw[dest++]=(byte)((raw[q]+raw[q+4]+raw[q+n*4]+raw[q+n*4+4]+2)/4);
            }
        }
        Require(start==output.Length);
        return output;
    }
}
