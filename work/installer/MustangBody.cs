using System;
using System.Collections.Generic;

// Original GT350 tribute shell. Stations are in metres, measured from the
// midpoint of the 108-inch wheelbase. Work in height above ground here.
internal static partial class MustangMesh {
    static V P(double x,double height,double z){return new V(x,-height,z);}
    static readonly V Up=P(0,1,0),Back=P(0,0,1),Front=P(0,0,-1);
    static readonly int[] Both={-1,1};
    const int Ivory=0,Black=1,Steel=2,Silver=3,Shadow=4,Blue=5;
    static Point Solid(V p,int color){return new Point(p,240+80*color,963);}
    static Point Top(V p){return new Point(p,512+500*p.x,602+18*p.z);}
    static Point Side(V p){return new Point(p,512+(p.z-.14)*212,(p.x>0?12:192)+(.97+p.y)*212);}
    static Point End(V p,int s){return new Point(p,(s>0?768:256)+256*p.x,376+(.96+p.y)*224);}
    static Point GlassUV(V p){return new Point(p,810+148*p.x,704+(1.34+p.y)*440);}
    static V Lerp(V a,V b,double t){return a+(b-a)*t;}
    static void Q(Part part,V n,V a,V b,V c,V d,int color){
        part.Quad(n,Solid(a,color),Solid(b,color),Solid(c,color),Solid(d,color),
                  color==Black || color==Shadow ? Part.Matte:Part.Enamel);
    }
    static void Strip(Part part,V n,V[] row,V[] next,Func<V,Point> map){
        for(int i=1;i<row.Length;i++)
            part.Quad(n,map(row[i-1]),map(row[i]),map(next[i-1]),map(next[i]));
    }

    // Pressed shoulder line, indented door and rolled arch lip. The lower
    // edge walks around the tyre, then folds inwards into the wheel well.
    static double Shoulder(double z){
        return .902-.034*Math.Max(0,-z-.96)-.022*Math.Max(0,(-z-1.96)/.096)
               +.039*Math.Min(1,Math.Max(0,(z-.615)*4.7));
    }
    static V[] SideRow(int s,double z,double bottom,double lip){
        double flared=Math.Max(0,1-Math.Abs(Math.Abs(z)-1.37)/.76);
        double w=.854+.021*flared-.128*Math.Max(0,Math.Abs(z-.145)-2);
        double belt=Shoulder(z);
        double indent=.037*Math.Min(1,Math.Max(0,(.916-z)*13));
        double crease=.708+.007*Math.Max(0,-z);
        double sill=Math.Max(.373,bottom+(z>2.26?.077:.036));
        return new[]{
            P(s*(w-.055+.077*lip),bottom,z),P(s*(w-indent+.019*lip),sill,z),
            P(s*(w+.016*lip),crease,z),P(s*(w-.010),belt-.068,z),P(s*(w-.040),belt-.016,z),
            P(s*.75,belt,z)
        };
    }
    static void Flank(Part body,int s){
        V side=P(s,0,0);
        V[] prev=null;
        Action<double,double,double> station=(z,h,lip)=>{
            V[] r=SideRow(s,z,h,lip);
            if(prev!=null){
                Strip(body,side+Up*.02,prev,r,Side);
                V a=prev[0],b=r[0],u=P(s*.55,-a.y,a.z),v=P(s*.55,-b.y,b.z);
                Q(body,Up*(-1),a,b,u,v,Black);
            }
            prev=r;
        };
        station(-2.056,.315,0);station(-1.96,.269,0);
        foreach(int axle in Both){
            double z=axle*1.37;
            station(z-.376,.219,0);
            for(int i=0;i<=10;i++){
                double a=Math.PI*i/10;
                station(z-.349*Math.Cos(a),.299+.348*Math.Sin(a),1);
            }
            station(z+.376,.219,0);
            if(axle<0){
                station(-.96,.216,0);station(-.645,.218,0);station(.615,.218,0);
                station(.83,.217,0);station(.929,.216,0);
            }
        }
        station(1.84,.274,0);station(2.12,.301,0);station(2.26,.347,0);station(2.376,.444,0);
        Q(body,side,P(s*.55,.245,-1.75),P(s*.55,.236,1.746),P(s*.55,.78,-1.75),P(s*.55,.78,1.746),Black);
    }

    // The top edge of each fender meets the bonnet seam. Preserve the
    // centre stripe spacing on both the raised intake and the curved hood.
    static double NoseDepth(double x){
        return -2.056-.062*Math.Max(0,1-Math.Abs(x)/.59);
    }
    // Both the fastback roof and the tail panel use these exact end rows.
    // Matching the intermediate flank stations keeps the panel edges
    // together when the damage system moves the body vertices.
    static V[] DeckRow(int s,double z){
        double h=Shoulder(z);
        if(z>0){
            double top=.967-.024*(z-1.84);
            return new[]{P(0,top,z),P(.365*s,top-.005,z),P(.566*s,top-.022,z),
                         P(.572*s,top-.023,z),P(.604*s,top-.012,z),P(.75*s,h,z)};
        }
        double crown=.928-.019*(-z-.645)-.041*Math.Max(0,-z-1.96)/.096;
        if(z==-.645){
            V[] end=RoofRow(s,z,crown,.75,h);
            return new[]{end[0],end[1],Lerp(end[1],end[2],.42),Lerp(end[1],end[2],.48),
                         Lerp(end[1],end[2],.51),end[2],end[5]};
        }
        V[] row={P(0,crown,z),P(.365*s,crown-.005,z),P(.55*s,crown-.016,z),
                 P(.566*s,crown-.022,z),P(.572*s,crown-.023,z),P(.604*s,crown-.012,z),P(.75*s,h,z)};
        if(z==-2.056)for(int j=0;j<row.Length-1;j++)row[j].z=(float)NoseDepth(row[j].x);
        return row;
    }
    static void Deck(Part body,Part hood,int s){
        V[] prev=null;
        foreach(double z in new[]{-2.056,-1.96,-1.37,-.96,-.645,1.84,2.12,2.26,2.376}){
            V[] row=DeckRow(s,z);
            int seam=z<0?3:2;
            if(prev!=null && z!=1.84)for(int i=0;i<row.Length-1;i++){
                if(i==seam)Q(body,Up,prev[i],prev[i+1],row[i],row[i+1],Shadow);
                else {
                    Part p=z<0 && i<seam?hood:body;
                    p.Quad(Up,Top(prev[i]),Top(prev[i+1]),Top(row[i]),Top(row[i+1]));
                }
            }
            prev=row;
        }
        V[] front={P(0,.954,-1.59),P(.14*s,.953,-1.59),P(.159*s,.949,-1.59),P(.18*s,.904,-1.59)};
        V[] rear={P(0,.924,-.913),P(.121*s,.923,-.913),P(.14*s,.921,-.913),P(.15*s,.918,-.913)};
        Strip(hood,Up,front,rear,Top);
        Q(hood,Front,P(0,.904,-1.585),P(.17*s,.904,-1.585),front[0],front[2],Black);
        Q(hood,Front,front[0],front[2],front[0]-Up*.008,front[2]-Up*.008,Blue);
        // Scuttle vents and the hood pin heads.
        for(int k=0;k<9;k++){
            double x=(k+.55)*.030*s;
            Q(hood,Up,P(x,.927,-.845),P(x+.008*s,.927,-.845),
                P(x,.929,-.748),P(x+.008*s,.929,-.748),Shadow);
        }
        V pin=P(s*.457,.895,-1.952);
        Disc(hood,pin,Up,.023,.023,Steel);
    }

    // Swept front glass and the steeply tapered rear light share curved
    // transverse sections with the roof. Narrow brightwork follows the seals.
    static V[] RoofRow(int s,double z,double height,double width,double side){
        return new[]{P(0,height,z),P(.62*s*width,height-.007,z),P(.89*s*width,height-.018,z),
                     P(.93*s*width,height-.023,z),P(.978*s*width,side+.01,z),P(s*width,side,z)};
    }
    static void Cabin(Part body,Part glass,Part inside,int s){
        V[][] roof={
            RoofRow(s,-.645,.928,.75,.902),RoofRow(s,-.627,.941,.745,.916),
            RoofRow(s,-.175,1.237,.628,1.20),RoofRow(s,-.157,1.249,.624,1.213),
            RoofRow(s,-.033,1.297,.61,1.242),RoofRow(s,.284,1.319,.607,1.252),
            RoofRow(s,.617,1.31,.614,1.23),RoofRow(s,.782,1.28,.627,1.193),
            RoofRow(s,.806,1.272,.63,1.18),RoofRow(s,1.663,1.015,.718,.974),
            RoofRow(s,1.692,1.007,.722,.968),DeckRow(s,1.84)
        };
        roof[0][3]=Lerp(roof[0][2],roof[0][5],.34);
        roof[0][4]=Lerp(roof[0][2],roof[0][5],.81);
        for(int j=1;j<roof.Length;j++)for(int k=1;k<roof[j].Length;k++){
            V a=roof[j-1][k-1],b=roof[j-1][k],c=roof[j][k-1],d=roof[j][k];
            bool pane=j==2 || j==9;
            if(pane && k<3)glass.Quad(Up,GlassUV(a),GlassUV(b),GlassUV(c),GlassUV(d),Part.Glass);
            else if((pane && k==3) || ((j==1 || j==3 || j==8 || j==10) && k<4))
                Q(body,Up,a,b,c,d,Steel);
            else body.Quad(Up,Top(a),Top(b),Top(c),Top(d));
            if(!pane || k>=3)Q(inside,Up*(-1),a,b,c,d,Shadow);
        }
        V n=P(s,0,0);
        // Window surround between the roof rail and belt line. The final
        // bays are sheet metal with the five recessed fastback extractors.
        double[] pillars={-.645,-.622,-.568,-.318,-.06,.27,.58,.695,.737,1.453,1.694,1.84};
        V[] baseLine=Array.ConvertAll(pillars,z=>P(.75*s,Shoulder(z),z));
        for(int j=1;j<roof.Length;j++){
            V a=baseLine[j-1],b=baseLine[j],c=roof[j-1][5],d=roof[j][5];
            if(j==1 || j==11){
                // Taper the ends to a point by splitting the long edge.
                V t=j==1?a:b,l=j==1?b:a,r=j==1?d:c;
                V mid=Lerp(l,r,.5),m=(t+l+r)*(1.0/3);
                Q(body,n,t,Lerp(t,l,.5),Lerp(t,r,.5),m,Ivory);
                Q(body,n,l,mid,Lerp(t,l,.5),m,Ivory);
                Q(body,n,r,mid,Lerp(t,r,.5),m,Ivory);
            }else if(j>=3 && j<=7){
                V e=Lerp(a,c,.029),f=Lerp(b,d,.029),g=Lerp(a,c,.947),h=Lerp(b,d,.947);
                Q(body,n,a,b,e,f,Steel);
                glass.Quad(n,GlassUV(e),GlassUV(f),GlassUV(g),GlassUV(h),Part.Glass);
                Q(body,n,g,h,c,d,Steel);
            }else Q(body,n,a,b,c,d,j==8?Steel:Ivory);
            if(j>=8 && j<11){
                Q(inside,n*(-1),a,b,c,d,Shadow);
                if(inside!=body)Q(body,n*(-1),a,b,c,d,Black);
            }
        }
        V lo=baseLine[8],hi=roof[8][5],lo2=baseLine[9],hi2=roof[9][5];
        for(int k=0;k<5;k++){
            double t=.105+.130*k;
            V a=Lerp(lo,lo2,t)+n*.006,b=Lerp(hi,hi2,t)+n*.006;
            V l=Lerp(a,b,.14),r=Lerp(a,b,.87),shift=Back*.026;
            V f=l+shift+n*.018,g=r+shift+n*.018;
            Q(body,n,l,f,r,g,Shadow);
            Q(body,n,f,l+shift*3.45,g,r+shift*3.8,Ivory);
            Q(body,Up,r,g,r+shift*1.5,r+shift*3.8+n*.002,Ivory);
            Q(body,Up*(-1),l,f,l+shift*1.5,l+shift*3.45+n*.002,Ivory);
        }
        // Quarter-light divider and chrome handle.
        V bar=P(.757*s,.91,-.314),tip=P(.635*s,1.21,-.151);
        Q(body,n,bar,bar+Back*.013,tip,tip+Back*.013,Silver);
        V handle=P(.861*s,.845,.535);
        Q(body,n,handle,handle+Back*.156,handle+Up*.015,handle+Up*.015+Back*.156,Steel);
        Disc(body,handle+Back*.134-Up*.038,n,.012,.014,Steel);
        if(s>0){
            V mount=P(.786,.88,-.267),mirror=P(.873,.978,-.281);
            V brace=P(.028,0,0);
            Q(body,Back,mount,mount+brace,mirror,mirror+brace,Steel);
            Q(body,Front,mount,mount+brace,mirror,mirror+brace,Silver);
            Q(body,n,mount,mount+Back*.048,mirror,mirror+Back*.027,Steel);
            Disc(body,mirror,Back,.059,.046,Silver);
            Disc(body,mirror,Front,.059,.046,Steel);
        }
    }

    // Faceted circular lens with a continuous radial UV chart. The outer
    // ring returns to the body, the centre uses short parallel chord strips.
    const int Head=6,Cap=7,Indicator=8;
    static Point Lens(V p,double x,double h,int type){
        if(type<Head)return Solid(p,type);
        return new Point(p, (type==Head?282:type==Cap?456:602)+x*(type==Indicator?50:76),
                           797-h*(type==Indicator?50:76));
    }
    static void Disc(Part part,V center,V n,double rx,double ry,int type){
        V right=Math.Abs(n.x)>.5?Back:P(1,0,0),vertical=Math.Abs(n.y)>.5?Back:Up;
        int steps=type==Head?9:type==Cap?7:4;
        Point left=new Point(),rightPt=new Point();
        V axis=right*rx,height=vertical*ry;
        for(int i=0;i<=steps;i++){
            // Half a facet at each end avoids collapsed pole triangles.
            double rad=Math.PI*(i+.5)/(steps+1),x=Math.Sin(rad),h=Math.Cos(rad);
            Point l=Lens(center+height*h-axis*x,-x,h,type),r=Lens(center+height*h+axis*x,x,h,type);
            if(i!=0){
                part.Quad(n,left,rightPt,l,r,type==Head?Part.Bulb:Part.Enamel);
                if(type>=Head){
                    V delta=n*(-.041);
                    Q(part,right*(-1),left.p,l.p,left.p+delta,l.p+delta,Steel);
                    Q(part,right,rightPt.p,r.p,rightPt.p+delta,r.p+delta,Steel);
                }
            }
            left=l;rightPt=r;
        }
    }

    // Both ends wrap onto the fender stations. The chrome bumpers stand
    // proud of the valances, independently of the grille and trunk.
    static void Fascia(Part body,int s){
        V n=Back*s;
        double z=s<0?-2.056:2.376;
        V[] prev=null;
        foreach(int side in Both){
            V[] shape=SideRow(side,z,s<0?.315:.444,0);
            foreach(V lip in DeckRow(side,z)){
                double x=Math.Abs(lip.x);
                V[] r=new V[6];
                double h=s<0?.8602:.9541;
                double low=s<0?.264:.286+.088*Math.Max(0,(x-.47)/.134);
                // Recess at lamp height and below the blade.
                double[] levels={low,s>0?.49:.396,.522,.573,h-(s<0?.028:.081)};
                for(int k=0;k<levels.Length;k++){
                    double inset=k==0?.106:k==1?.014:k>=3?(s<0?.040:.014):0;
                    r[k]=P(lip.x,levels[k],z-inset*s);
                }
                r[5]=lip;
                if(x==.75)r=shape;
                if(x!=0)Strip(body,n,prev,r,v=>End(v,s));
                prev=r;
            }
        }
        double y=s<0?.438:.532;
        double reach=s<0?2.16:2.454;
        foreach(int side in Both){
            V[] before=null;
            foreach(double x in new[]{0,.43,.70,.79,.839,.859,.86}){
                double a=x<.7?reach-.037*x:x==.7?reach-.035:x==.79?reach-.043:
                         x==.839?reach-.079:x==.859?reach-.122:reach-(s<0?.293:.23);
                double over=x>.84?.016:0;
                V[] blade={P(side*x,y+.037-over,z-.075*s),P(side*x,y+.037-over,s*(a-.026)),
                     P(side*x,y+.018,s*a),P(side*x,y-.013,s*a),P(side*x,y-.037+over,s*(a-.019)),
                     P(side*x,y-.04+over,z-.075*s)};
                if(x>.78){
                    double dz=x==.79?.069:x==.839?.054:.026;
                    blade[0]=blade[1]+P(-.036*side,0,-s*dz);
                    blade[5]=blade[4]+P(-.036*side,0,-s*dz);
                }
                int[] tones={Steel,Silver,Steel,Shadow,Steel};
                if(before!=null)for(int j=0;j<5;j++)
                    Q(body,j==0?Up:j==4?Up*(-1):n+P(side,0,0),before[j],before[j+1],blade[j],blade[j+1],tones[j]);
                before=blade;
            }
            V foot=P(side*.433,.282,z-s*.026),head=P(side*.449,y,s*(reach-.006));
            V edge=P(.024,0,0);
            Q(body,n,foot,foot+edge,head,head+edge,Steel);
            Q(body,n,foot+edge,foot+edge*1.3,head+edge,head+edge*1.3,Silver);
        }
    }

    // The Classic rig can shake loose its wing after an impact. Give that
    // socket the small chrome lock surround, with solid sheet metal behind
    // it and a closed back on the trim if it breaks away.
    static void TrunkLock(Part trim){
        V center=P(0,.91,2.38);
        V[] edge={P(-.01,.024,0),P(.01,.024,0),P(.024,.01,0),P(.024,-.01,0),
                  P(.01,-.024,0),P(-.01,-.024,0),P(-.024,-.01,0),P(-.024,.01,0)};
        V[] rim=Array.ConvertAll(edge,v=>center+v);
        V[] mount=Array.ConvertAll(rim,v=>v-Back*.024);
        V[] slot=Array.ConvertAll(edge,v=>center+new V(v.x*.12,v.y*.44,.004));
        for(int i=0;i<8;i++){
            int j=(i+1)%8;
            Q(trim,edge[i]+edge[j],mount[i],mount[j],rim[i],rim[j],Steel);
            Q(trim,Back,rim[i],rim[j],slot[i],slot[j],i<2 || i==7?Silver:Steel);
        }
        foreach(V[] face in new[]{mount,slot}){
            V normal=face==mount?Front:Back;
            Q(trim,normal,face[0],face[1],face[7],face[2],Black);
            Q(trim,normal,face[7],face[2],face[6],face[3],Black);
            Q(trim,normal,face[6],face[3],face[5],face[4],Black);
        }
    }

    static void Lamps(Part body,Part light,Part brake,int s){
        V center=P(.692*s,.705,-2.061);
        Disc(light,center,Front,.105,.105,Head);
        // Recessed sealed beams under the projecting fender eyebrows.
        for(int k=0;k<20;k++){
            double a=k*Math.PI/10,b=(k+1)*Math.PI/10;
            V r=P(Math.Cos(a),Math.Sin(a),0),t=P(Math.Cos(b),Math.Sin(b),0);
            V u=center+r*.114+Front*.003,v=center+t*.114+Front*.003;
            Q(body,Front,center+r*.104,center+t*.104,u,v,k<10?Steel:Silver);
            Q(body,Front,u,v,center+r*.127+Back*.025,center+t*.127+Back*.025,Shadow);
        }
        V a0=P(.56*s,.822,-2.083),b0=P(.765*s,.817,-2.079);
        Q(body,Up,a0,b0,P(.56*s,.85,-2.029),P(.765*s,.846,-2.029),Ivory);
        Q(body,Front,a0,b0,a0-Up*.012,b0-Up*.012,Ivory);
        Disc(body,P(.666*s,.346,-2.054),Front,.044,.042,Indicator);
        // Three raised ruby lenses per unit, each inside its own chrome bezel.
        for(int k=-1;k<=1;k++){
            double x=s*.602+k*.065;
            V a=P(x-.034,.632,2.392),b=P(x+.034,.632,2.392);
            V shift=P(0,.162,0);
            brake.Quad(Back,new Point(a,205,909),new Point(b,269,909),
                      new Point(a+shift,205,882),new Point(b+shift,269,882));
            Q(brake,Up,a+shift,b+shift,a+shift-Back*.054,b+shift-Back*.054,Silver);
            Q(brake,P(1,0,0),b,b+shift,b-Back*.054,b+shift-Back*.054,Steel);
            Q(brake,P(-1,0,0),a,a+shift,a-Back*.054,a+shift-Back*.054,Steel);
        }
        V pipe=P(s*.485,.256,2.32);
        Disc(body,pipe,Back,.047,.045,Steel);
        Disc(body,pipe+Back*.004,Back,.039,.037,Black);
    }
    static void Engine(Part engine){
        Q(engine,Up,P(-.58,.72,-2.041),P(.58,.72,-2.041),P(-.58,.73,-.69),P(.58,.73,-.69),Black);
        foreach(int s in Both){
            V a=P(.17*s,.823,-1.69),b=P(.307*s,.778,-1.69);
            Q(engine,Up,a,b,a+Back*.55,b+Back*.55,Steel);
            for(int i=0;i<5;i++){
                V rib=Lerp(a,b,(i+1)/7.0)+Up*.004;
                Q(engine,Up,rib,rib+P(s*.01,0,0),rib+Back*.55,rib+Back*.55+P(s*.01,0,0),Silver);
            }
        }
        V intake=P(0,.859,-1.36);
        Disc(engine,intake,Up,.234,.234,Silver);
        Disc(engine,intake+Up*.01,Up,.212,.212,Black);
        Disc(engine,intake+Up*.015,Up,.017,.017,Steel);
    }
    static Dictionary<string,Part> Body(bool arcade){
        var parts=new Dictionary<string,Part>();
        var body=parts["body"]=new Part(arcade);
        Func<string,Part> create=name=>arcade?body:(parts[name]=new Part());
        Part hood=create("bonnet"),glass=create("windows"),inside=create("interior");
        foreach(int s in Both){
            Flank(body,s);Deck(body,hood,s);
            Cabin(body,glass,inside,s);
            Fascia(body,s);
            string side=s>0?" l":" r";
            Lamps(body,create("headlamp"+side),create("brakelight"+side),s);
        }
        TrunkLock(create("wing"));
        MustangInterior(parts,inside,arcade);
        Disc(body,P(0,.711,2.419),Back,.073,.073,Cap);
        Q(body,Up*(-1),P(-.58,.224,-1.718),P(.58,.224,-1.718),P(-.58,.224,1.72),P(.58,.224,1.72),Black);
        if(!arcade){
            Engine(create("engine bay"));
            // The close driving view uses the cockpit shell instead of body.
            parts["body_hr"]=body;
        }
        return parts;
    }
}
