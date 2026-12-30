using System;
using System.Collections.Generic;
using System.IO;
using System.Text;

// Convert just the verified Classic rig in the player's installation. All parts
// keep their original names and indices so the engine still finds its sockets.
internal static partial class MustangMesh {
    const string Donor="lancia stratos", Stem="ford mustang65";
    static int I(byte[] b,int at){return BitConverter.ToInt32(b,at);}
    static float F(byte[] b,int at){return BitConverter.ToSingle(b,at);}
    static void Write(byte[] b,int at,float f){Buffer.BlockCopy(BitConverter.GetBytes(f),0,b,at,4);}
    static void Require(bool ok){
        if(!ok)throw new InvalidDataException("Unexpected Classic car mesh layout.");
    }
    static string Name(byte[] b,int at,int limit){
        int end=Array.IndexOf(b,(byte)0,at,limit);
        Require(end>=at);
        return Encoding.ASCII.GetString(b,at,end-at);
    }
    static void Rename(byte[] b,int at,string name){
        var bytes=Encoding.ASCII.GetBytes(name.Replace(Donor,Stem));
        Require(name.Length==bytes.Length);
        Buffer.BlockCopy(bytes,0,b,at,bytes.Length);
    }

    struct V {
        internal float x,y,z;
        internal V(double x,double y,double z){this.x=(float)x;this.y=(float)y;this.z=(float)z;}
        public static V operator +(V a,V b){return new V(a.x+b.x,a.y+b.y,a.z+b.z);}
        public static V operator -(V a,V b){return new V(a.x-b.x,a.y-b.y,a.z-b.z);}
        public static V operator *(V a,double f){return new V(a.x*f,a.y*f,a.z*f);}
        internal static V Cross(V a,V b){return new V(a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x);}
        internal double Dot(V b){return x*b.x+y*b.y+z*b.z;}
        internal V Unit(){double n=Math.Sqrt(Dot(this));Require(n>1e-10);return this*(1/n);}
        internal void Save(byte[] b,int at){Write(b,at,x);Write(b,at+4,y);Write(b,at+8,z);}
    }
    static V Read(byte[] b,int at){return new V(F(b,at),F(b,at+4),F(b,at+8));}
    static int Start(byte[] q){
        Require(I(q,0)==7 && I(q,4)==2 && I(q,28)==11);
        return checked(q.Length-I(q,16)*64-2*(I(q,20)+I(q,24)));
    }

    // One surface per QTO material group. Build the triangle list and an
    // equivalent strip with even-parity degenerate joins for older devices.
    struct Point {
        internal V p;
        internal float u,v;
        internal Point(V pos,double u,double v){p=pos;this.u=(float)(u/1024);this.v=(float)(v/1024);}
    }
    class Surface {
        internal readonly List<Point> points=new List<Point>();
        internal readonly List<V> normals=new List<V>();
        internal readonly List<ushort> faces=new List<ushort>(),strip=new List<ushort>();
        readonly Dictionary<Point,ushort> chart=new Dictionary<Point,ushort>();
        ushort Vertex(Point p,V normal){
            ushort i;
            // Share the smooth parts of each UV island. Keep sharp creases
            // at the sill, glass seals and the returns on the brightwork.
            if(chart.TryGetValue(p,out i) && normals[i].Dot(normal)>.76){
                normals[i]=(normals[i]+normal).Unit();
                return i;
            }
            i=checked((ushort)points.Count);
            chart[p]=i;points.Add(p);normals.Add(normal);
            return i;
        }
        internal void Quad(V outwards,Point a,Point b,Point c,Point d){
            V n=V.Cross(b.p-a.p,c.p-a.p);
            if(n.Dot(outwards)<0){Point t=a;a=b;b=t;t=c;c=d;d=t;n=n*(-1);}
            n=n.Unit();
            ushort i=Vertex(a,n),j=Vertex(b,n),k=Vertex(c,n),l=Vertex(d,n);
            faces.AddRange(new[]{i,j,k,k,j,l});
            int end=strip.Count;
            if(end>0 && strip[end-2]==i && strip[end-1]==j){
                strip.Add(k);strip.Add(l);return;
            }
            if(end>0){strip.Add(strip[end-1]);strip.Add(i);}
            strip.AddRange(new[]{i,j,k,l});
        }
    }

    class Part {
        internal const int Enamel=0x3086, Matte=0x3006, Glass=0x308e, Bulb=0xb086;
        // The showroom uses the arcade model. Its vertex colours modulate
        // the paint and it doesn't bind the race lighting or chrome passes.
        readonly bool arcade;
        readonly SortedDictionary<int,List<Surface>> batches=new SortedDictionary<int,List<Surface>>(
            Comparer<int>.Create((a,b)=>b.CompareTo(a)));
        internal Part(bool arcade=false){this.arcade=arcade;}
        internal void Quad(V outwards,Point a,Point b,Point c,Point d,int material=Enamel){
            if(arcade)material=material==Glass?0x300e:Matte;
            List<Surface> group;
            if(!batches.TryGetValue(material,out group))batches.Add(material,group=new List<Surface>());
            // Keep individual draws within the size of the original strips.
            if(group.Count==0 || group[group.Count-1].strip.Count>1740)group.Add(new Surface());
            group[group.Count-1].Quad(outwards,a,b,c,d);
        }
        internal byte[] Encode(string folder,V origin,string texture,int joint){
            var surfaces=new List<KeyValuePair<int,Surface>>();
            foreach(var batch in batches)foreach(var s in batch.Value)
                surfaces.Add(new KeyValuePair<int,Surface>(batch.Key,s));
            int nv=0,ni=0,ns=0;
            foreach(var pair in surfaces){var s=pair.Value;nv+=s.points.Count;ni+=s.faces.Count;ns+=s.strip.Count;}
            Require(nv>0 && nv<65536);
            using(var output=new MemoryStream())
            using(var w=new BinaryWriter(output)){
                foreach(int value in new[]{7,2,surfaces.Count,1,nv,ni,ns,11})w.Write(value);
                int iv=0,ii=0,st=0,index=0;
                foreach(var pair in surfaces){
                    var s=pair.Value;
                    w.Write(index++); w.Write(0); w.Write(0); w.Write(pair.Key); w.Write((byte)0);
                    foreach(int value in new[]{ii,s.faces.Count,s.faces.Count/3,0,0,iv,iv+s.points.Count,
                                                  st,s.strip.Count,s.strip.Count-2})w.Write(value);
                    iv+=s.points.Count;ii+=s.faces.Count;st+=s.strip.Count;
                }
                w.Write(Encoding.ASCII.GetBytes(folder+"\\"+texture+"\0"));
                foreach(var pair in surfaces)for(int j=0;j<pair.Value.points.Count;j++){
                    var s=pair.Value;
                    Point t=s.points[j];V v=t.p-origin,n=s.normals[j];
                    w.Write(v.x);w.Write(v.y);w.Write(v.z);
                    // RCX stores three blend weights and packed bone indices.
                    // Bind the entire wheel to the same joint as its donor.
                    w.Write(joint>=0?1f:0f);w.Write(0L);w.Write(joint>=0?joint:0);
                    w.Write(n.x);w.Write(n.y);w.Write(n.z);
                    w.Write(0xffffffffu);w.Write(0);
                    w.Write(t.u);w.Write(t.v);w.Write(1f);w.Write(0);
                }
                foreach(bool strips in new[]{false,true}){
                    int offset=0;
                    foreach(var pair in surfaces){
                        var s=pair.Value;
                        foreach(ushort j in strips?s.strip:s.faces)w.Write((ushort)(offset+j));
                        offset+=s.points.Count;
                    }
                }
                return output.ToArray();
            }
        }
    }

    static void Bounds(byte[] m,int at,byte[] q,V origin){
        int first=Start(q);
        V lo=Read(q,first)+origin,hi=lo;
        for(int i=1;i<I(q,16);i++){
            V p=Read(q,first+i*64)+origin;
            lo=new V(Math.Min(lo.x,p.x),Math.Min(lo.y,p.y),Math.Min(lo.z,p.z));
            hi=new V(Math.Max(hi.x,p.x),Math.Max(hi.y,p.y),Math.Max(hi.z,p.z));
        }
        lo.Save(m,at+36);hi.Save(m,at+48);((lo+hi)*.5).Save(m,at+60);
        origin.Save(m,at+120);
    }

    static V Position(string name,V p){
        if(name.StartsWith("wheelfront ") || name.StartsWith("wheelback ")){
            // Keep each tyre centred on its rim, including alternate tyres.
            p.x-=Math.Sign(p.x)*(name.StartsWith("wheelback ")?.032f:.018f);
            p.z=name.StartsWith("wheelfront ")?-1.37f:1.37f;
        }
        switch(name){
        case "headlamp halo":return P(.692,.711,-2.094);
        case "headlamp l":case "headlamp r":return P(Math.Sign(p.x)*.692,.711,-2.10);
        case "brake halo":case "tail-light halo":return P(.602,.727,2.411);
        case "brakelight l":case "brakelight r":return P(Math.Sign(p.x)*.602,.727,2.391);
        case "exhaust_flash":return P(.485,.256,2.341);
        case "reverse halo":return P(.67,.386,2.385);
        case "bonnet_pivot":return P(0,.92,-.808);
        case "bonnet":return P(0,.90,-1.47);
        case "wing_pivot":case "wing":return P(0,.947,2.33);
        case "wiper r":case "wiper r_pivot":return p+P(0,.105,.018);
        }
        return p;
    }

    // Edge files contain the same local points as their corresponding QTO.
    // Transform both representations identically, preserving topology.
    static V Hull(V v){return new V(v.x,v.y*1.10,v.z*1.225);}
    static void FitHull(byte[] q,byte[] edges,ref V origin){
        int pos=Start(q),count=I(edges,0);
        Require(count>0 && edges.Length==32+count*12+I(edges,4)*8);
        origin=Hull(origin)+new V(0,.018,.148);
        origin.Save(edges,8);
        for(int i=0;i<count;i++)Hull(Read(edges,32+i*12)).Save(edges,32+i*12);
        for(int i=0;i<I(q,16);i++,pos+=64){
            Hull(Read(q,pos)).Save(q,pos);
            V n=Read(q,pos+28);
            if(n.Dot(n)>.01)new V(n.x,n.y/1.10,n.z/1.225).Unit().Save(q,pos+28);
        }
    }
    static void FitCameras(byte[] cameras){
        Require(I(cameras,4)==cameras.Length-8 && (cameras.Length-8)%628==0);
        for(int p=8;p<cameras.Length;p+=628){
            string name=Name(cameras,p,256);
            V v=Read(cameras,p+588);
            switch(name){
            case "driver 01":case "driver 02":v=DriverView(name,cameras,p);break;
            case "bonnet":v.y=-1.024f;v.z=-1.06f;break;
            case "bumper":v.z=-2.215f;break;
            case "rear bumper":v.z=2.52f;break;
            case "front left wheel":case "front right wheel":v.z-=.29f;break;
            case "rear left wheel":case "rear right wheel":v.z+=.19f;break;
            default:v=v*1.17+new V(0,0,.125);break;
            }
            v.Save(cameras,p+588);
        }
    }

    internal static byte[] Build(byte[] source,string folder,bool outro){
        var a=new RcxArchive(source);
        var ids=new Dictionary<string,int>();
        var changes=new Dictionary<int,byte[]>();
        int count=I(source,8);
        Require(Name(source,308,256)==folder+"\\" && folder.Contains(Donor));
        string dest=folder.Replace(Donor,Stem);
        for(int i=2;i<count;i++)ids.Add(Name(source,12+i*296,256),i);
        int model=ids[folder+".msh"];
        byte[] m=a.Read(model);
        Require(I(m,0)==unchecked((int)0xb00b10ad) && m.Length==8+136*I(m,4));
        var shells=outro?new Dictionary<string,Part>():Body(folder.EndsWith("_arcade"));
        for(int at=8;at<m.Length;at+=136){
            string name=Name(m,at,32);
            int i=ids[name+".qto"];
            byte[] q=a.Read(i);
            V origin=Read(m,at+120),next=outro?origin:Position(name,origin);
            Part shape;
            if(shells.TryGetValue(name,out shape)){
                int joint=-1;
                if(name=="steering wheel" || name=="int steering wheel"){
                    int bind=Start(q)+12;
                    joint=I(q,bind+12);
                    Require(F(q,bind)==1f && joint==(name=="int steering wheel"?28:29));
                }
                bool cabin=name=="dashboard" || joint>=0;
                q=shape.Encode(dest,next,cabin?"interior.tex":"exterior.tex",joint);
                Bounds(m,at,q,next);
                shells.Remove(name);
            }else{
                int offset=32+I(q,8)*57;
                for(int j=0;j<I(q,12);j++){
                    string path=Name(q,offset,Start(q)-offset);
                    Require(path.StartsWith(folder+"\\",StringComparison.Ordinal));
                    Rename(q,offset,path);offset+=path.Length+1;
                }
                Require(offset==Start(q));
                if(name.EndsWith("_xmesh")){
                    int e=ids[name+".edg"];
                    byte[] edges=a.Read(e);
                    FitHull(q,edges,ref next);changes.Add(e,edges);
                }
                if(!origin.Equals(next))Bounds(m,at,q,next);
            }
            changes.Add(i,q);
        }
        Require(shells.Count==0);
        if(!outro){
            changes.Add(model,m);
            foreach(string name in new[]{"exterior.tex","interior.tex","wheel.tex","wheel A.tex","wheel01.tex","dustmap.tex","mudmap.tex","cameras.bin"}){
                int i;
                if(!ids.TryGetValue(name,out i))continue;
                byte[] original=a.Read(i);
                if(name=="cameras.bin"){FitCameras(original);changes.Add(i,original);}
                else if(name=="interior.tex")changes.Add(i,CabinTexture(original));
                else changes.Add(i,MustangPaint.Make(name,original));
            }
        }
        byte[] result=a.Build(changes);
        for(int i=1;i<count;i++){
            int p=12+i*296;
            string name=Name(source,p,256);
            if(name.Contains(Donor))Rename(result,p,name);
        }
        return result;
    }
}
