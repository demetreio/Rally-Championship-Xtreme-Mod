using System;
using System.Collections.Generic;
using System.IO;
using System.Text;

// Build an independent, same-length namespace in the player's Impreza archives.
// QTO texture paths are embedded in each decoded mesh, even in the outro cars.
internal static class ImprezaMesh
{
    const string Original = "subaru impreza01", NewCar = "subaru impreza04";
    const int Record = 296, Part = 136, Vertex = 64;
    static readonly byte[] Stem = Encoding.ASCII.GetBytes(NewCar);

    public static byte[] ConvertArchive(byte[] source) { return Convert(source, false); }
    public static byte[] ConvertOutro(byte[] source) { return Convert(source, true); }

    static void Check(bool ok)
    {
        if (!ok) throw new InvalidDataException("Unexpected Impreza 2001 model layout.");
    }

    static string Name(byte[] bytes, int p, int length)
    {
        int end = Array.IndexOf(bytes, (byte)0, p, length);
        Check(end >= 0);
        return Encoding.ASCII.GetString(bytes, p, end-p);
    }

    static void Put(byte[] bytes, int p, int n) { Buffer.BlockCopy(BitConverter.GetBytes(n),0,bytes,p,4); }
    static void Put(byte[] bytes, int p, float n) { Buffer.BlockCopy(BitConverter.GetBytes(n),0,bytes,p,4); }
    static int Int(byte[] bytes, int p) { return BitConverter.ToInt32(bytes,p); }

    static byte[] Convert(byte[] source, bool outro)
    {
        var archive = new RcxArchive(source);
        int count = Int(source,8);
        Check(count > 2);
        string folder = Name(source,12+Record,256).TrimEnd('\\');
        bool arcade = folder == Original+"_arcade";
        Check(outro ? (folder == "driver_"+Original || folder == "codriver_"+Original)
                    : (folder == Original || arcade));
        int stem = folder.IndexOf(Original, StringComparison.Ordinal);
        var changes = new Dictionary<int,byte[]>();
        int model = -1;
        var meshes = new Dictionary<string,int>();
        for (int i=2; i<count; i++)
        {
            string filename = Name(source,12+i*Record,256);
            if (filename == folder+".msh") model = i;
            if (filename.EndsWith(".qto",StringComparison.OrdinalIgnoreCase))
                meshes.Add(Path.GetFileNameWithoutExtension(filename),i);
        }
        Check(model >= 0);
        byte[] msh = archive.Read(model);
        Check(msh.Length >= 8 && BitConverter.ToUInt32(msh,0) == 0xb00b10adU &&
              Int(msh,4) == meshes.Count && msh.Length == 8+meshes.Count*Part);
        int reshaped = 0;
        for (int part=8; part<msh.Length; part+=Part)
        {
            string name = Name(msh,part,32);
            int i;
            Check(meshes.TryGetValue(name,out i));
            byte[] q = archive.Read(i);
            Check(q.Length >= 32 && Int(q,0)==7 && Int(q,4)==2 && Int(q,28)==11);
            int nv=Int(q,16), ni=Int(q,20), ns=Int(q,24), groups=Int(q,8), textures=Int(q,12);
            Check(nv>0 && nv<=65535 && ni>0 && ni%3==0 && ns>=3 && groups>0 && textures>=0);
            int start=checked(q.Length-nv*Vertex-2*(ni+ns)), pos=checked(32+groups*57);
            Check(start>=pos);
            for (int t=0; t<textures; t++)
            {
                string path=Name(q,pos,start-pos);
                Check(path.StartsWith(folder+"\\",StringComparison.Ordinal));
                Buffer.BlockCopy(Stem,0,q,pos+stem,Stem.Length);
                pos+=path.Length+1;
            }
            Check(pos==start);
            if (!outro && ShapePart(name))
            {
                V origin=Read(msh,part+120);
                // The selected parts have translation-only matrices. Keep their
                // pivots and vertex order so detachment and damage still work.
                for (int k=0;k<12;k++) Check(BitConverter.ToSingle(msh,part+72+k*4)==(k%5==0?1:0));
                for (int j=0; j<nv; j++) Reshape(q,start+j*Vertex,origin);
                if (name=="headlamp l" || name=="headlamp r" || (arcade && name=="body"))
                    MapGlass(q,start,origin,arcade);
                if (name=="wing" || (arcade && name=="body"))
                    q=AddFins(q,start,origin);
                Bounds(msh,part,q,start,origin);
                reshaped++;
            }
            if (textures>0) changes.Add(i,q);
        }
        if (!outro)
        {
            Check(reshaped==(arcade ? 1 : 10));
            changes.Add(model,msh);
        }
        byte[] output=archive.Build(changes);
        for (int i=1;i<count;i++)
        {
            int p=12+i*Record;
            if (Name(source,p,256).StartsWith(folder,StringComparison.Ordinal))
                Buffer.BlockCopy(Stem,0,output,p+stem,Stem.Length);
        }
        return output;
    }

    static bool ShapePart(string name)
    {
        switch(name)
        {
            case "body": case "body_hr": case "wing": case "bonnet":
            case "headlamp l": case "headlamp r": case "bumper front":
            case "int front wing l": case "int front wing r": case "engine bay":
                return true;
            default: return false;
        }
    }

    struct V
    {
        public float X,Y,Z;
        public V(float x,float y,float z) { X=x; Y=y; Z=z; }
        public static V operator +(V a,V b) { return new V(a.X+b.X,a.Y+b.Y,a.Z+b.Z); }
        public static V operator -(V a,V b) { return new V(a.X-b.X,a.Y-b.Y,a.Z-b.Z); }
        public static V operator *(V a,float s) { return new V(a.X*s,a.Y*s,a.Z*s); }
        public static V Cross(V a,V b) { return new V(a.Y*b.Z-a.Z*b.Y,a.Z*b.X-a.X*b.Z,a.X*b.Y-a.Y*b.X); }
        public V Unit()
        {
            float n=(float)Math.Sqrt(X*X+Y*Y+Z*Z);
            return n>1e-12f ? this*(1/n) : this;
        }
    }
    static V Read(byte[] b,int p)
    {
        return new V(BitConverter.ToSingle(b,p),BitConverter.ToSingle(b,p+4),BitConverter.ToSingle(b,p+8));
    }
    static void Write(byte[] b,int p,V v) { Put(b,p,v.X); Put(b,p+4,v.Y); Put(b,p+8,v.Z); }

    static float Ramp(float a,float b,float x)
    {
        float t=Math.Max(0,Math.Min(1,(x-a)/(b-a)));
        return t*t*(3-2*t);
    }

    // One warp in car space for the separate detailed parts, cockpit fenders
    // and combined arcade shell. Units are metres, -Y is up and -Z is forward.
    static V Shape(V p)
    {
        float x=Math.Abs(p.X), h=-p.Y, front=-p.Z;
        if (front>1.75f)
        {
            // Taper the surrounding metal and recess the back of each lamp.
            float nose=Ramp(1.75f,1.91f,front);
            float lamp=nose*Ramp(.22f,.425f,x)*(1-Ramp(.68f,.84f,x))*
                       Ramp(.61f,.745f,h)*(1-Ramp(.915f,1.03f,h));
            float tip=Ramp(.435f,.67f,x);
            p.X+=Math.Sign(p.X)*lamp*(-.097f+.16f*tip);
            lamp*=Ramp(.692f,.80f,h);
            p.Y+=lamp*((.34f-.20f*tip)*(h-.79f)+.024f-.047f*tip);
            p.Z+=lamp*(tip-.45f)*.041f;
            float lip=nose*(1-Ramp(.38f,.46f,h));
            p.Z-=lip*.031f;
            p.X+=Math.Sign(p.X)*lip*Ramp(.35f,.78f,x)*.043f;
        }
        if (front>1.10f && front<1.58f && h>1.01f && x<.45f)
        {
            // Lift the bonnet intake lip, leaving the duct floor in place.
            float scoop=Ramp(1.10f,1.29f,front)*(1-Ramp(1.35f,1.58f,front))*
                        (1-Ramp(.317f,.45f,x))*Ramp(1.051f,1.089f,h);
            p.Y-=.043f*scoop;
            p.Z-=.016f*scoop;
            p.X+=.066f*scoop*p.X;
        }
        if (p.Z>1.70f && h>1.218f)
        {
            float blade=Ramp(1.218f,1.399f,h);
            p.Y-=blade*.065f;
            p.X+=Math.Sign(p.X)*Ramp(.40f,.60f,x)*blade*.086f;
        }
        return p;
    }

    // The donor has 10 perimeter points and three interior points per lens.
    // Match in car space (millimetres), so the bonnet, wings and lamp sockets
    // follow the same contour even on the single-piece arcade model. The first
    // three columns are the donor position, the last three the new surface.
    static readonly int[,] LampPoints={
        {422,730,2030, 386,795,2037}, {447,821,1996, 412,830,2010},
        {517,888,1963, 543,889,1972}, {584,912,1939, 670,917,1910},
        {643,892,1941, 736,912,1884}, {669,835,1954, 758,865,1888},
        {671,770,1969, 770,712,1945}, {643,715,1999, 688,692,1994},
        {562,679,2031, 460,675,2041}, {451,691,2033, 397,707,2045},
        {520,712,2032, 505,714,2041}, {532,782,2018, 491,773,2035},
        {554,838,1994, 591,818,2002}
    };
    static V FitLamp(V p,V dst)
    {
        if(p.Z> -1.93f || p.Y>-.67f || p.Y<-.92f)return dst;
        int x=(int)Math.Round(Math.Abs(p.X)*1000), h=(int)Math.Round(-p.Y*1000), z=(int)Math.Round(-p.Z*1000);
        for(int i=0;i<LampPoints.GetLength(0);i++)
            if(x==LampPoints[i,0] && h==LampPoints[i,1] && z==LampPoints[i,2])
                return new V(Math.Sign(p.X)*LampPoints[i,3]/1000f,-LampPoints[i,4]/1000f,-LampPoints[i,5]/1000f);
        return dst;
    }

    // Only the glass has its own UVs. Do not select by texture coordinates:
    // nearby bodywork and the sides of the lamp share the old texture island.
    static void MapGlass(byte[] q,int start,V origin,bool arcade)
    {
        int nv=Int(q,16), first=arcade ? 1266 : 0, count=arcade ? 28 : 14;
        int indices=start+nv*Vertex;
        Check((first+count)*3<=Int(q,20));
        var glass=new HashSet<int>();
        for(int i=first*3;i<(first+count)*3;i++)
            glass.Add(BitConverter.ToUInt16(q,indices+2*i));
        Check(glass.Count==(arcade ? 26 : 13));
        foreach(int i in glass)
        {
            Check(i<nv);
            int pos=start+i*Vertex;
            V p=Read(q,pos)+origin;
            float x=Math.Abs(p.X), h=-p.Y;
            Check(x>=.385f && x<=.771f && h>=.674f && h<=.918f && p.Z< -1.88f);
            Put(q,pos+48,(13f+(x-.390f)*173f)/512f);
            Put(q,pos+52,(362f+(.910f-h)*108f)/512f);
            // Smooth reflections across the curved lens and its outer return.
            Write(q,pos+28,new V(Math.Sign(p.X)*(.035f+.69f*Ramp(.425f,.79f,x)),
                                 -.135f-.42f*Ramp(.68f,.92f,h),-1f).Unit());
        }
    }

    static void Reshape(byte[] q,int pos,V origin)
    {
        V p=Read(q,pos)+origin, dst=FitLamp(p,Shape(p));
        if (dst.X==p.X && dst.Y==p.Y && dst.Z==p.Z) return;
        Write(q,pos,dst-origin);
        // Transform authored smooth normals with the cofactor of the local
        // derivative, preserving shading across duplicated vertices and seams.
        V dx=new V(.001f,0,0),dy=new V(0,.001f,0),dz=new V(0,0,.001f);
        V x=Shape(p+dx)-Shape(p-dx), y=Shape(p+dy)-Shape(p-dy), z=Shape(p+dz)-Shape(p-dz);
        V n=Read(q,pos+28);
        Write(q,pos+28,(V.Cross(y,z)*n.X+V.Cross(z,x)*n.Y+V.Cross(x,y)*n.Z).Unit());
    }

    static void Bounds(byte[] msh,int part,byte[] q,int start,V origin)
    {
        V min=Read(q,start)+origin,max=min;
        int n=Int(q,16);
        for (int i=1;i<n;i++)
        {
            V p=Read(q,start+i*Vertex)+origin;
            min=new V(Math.Min(min.X,p.X),Math.Min(min.Y,p.Y),Math.Min(min.Z,p.Z));
            max=new V(Math.Max(max.X,p.X),Math.Max(max.Y,p.Y),Math.Max(max.Z,p.Z));
        }
        Write(msh,part+36,min); Write(msh,part+48,max); Write(msh,part+60,(min+max)*.5f);
    }

    // The full wing and arcade shell each use one material. Extend both
    // triangle encodings with narrow carbon vanes between the two blades.
    static byte[] AddFins(byte[] q,int start,V origin)
    {
        int nv=Int(q,16), ni=Int(q,20), ns=Int(q,24);
        Check(Int(q,8)==1 && Int(q,53)==ni && Int(q,57)==ni/3 &&
              Int(q,73)==nv && Int(q,81)==ns && Int(q,85)==ns-2 && nv+64<65536);
        var v=new List<V>();
        var faces=new List<ushort>();
        var strip=new List<ushort>();
        int indices=start+nv*Vertex;
        for(int i=indices;i<indices+2*ni;i+=2) faces.Add(BitConverter.ToUInt16(q,i));
        for(int i=indices+2*ni;i<q.Length;i+=2) strip.Add(BitConverter.ToUInt16(q,i));
        foreach(float x in new float[]{-.39f,-.13f,.13f,.39f})
        {
            float u=Math.Abs(x);
            V a=new V(x-.009f,-1.199f+.018f*u,1.915f), b=new V(x-.009f,-1.184f+.017f*u,2.040f);
            V c=new V(x-.009f,-1.477f+.032f*u,2.023f), d=new V(x-.009f,-1.475f+.023f*u,2.145f);
            V w=new V(.018f,0,0);
            v.AddRange(new V[]{a+w,b+w,c+w,d+w, b,a,d,c, a,a+w,c,c+w, b+w,b,d+w,d});
        }
        for (int j=nv;j<nv+v.Count;j+=4)
        {
            ushort a=(ushort)j,b=(ushort)(j+1),c=(ushort)(j+2),d=(ushort)(j+3);
            faces.AddRange(new ushort[]{a,b,c,c,b,d});
            // Degenerate joins keep strip parity even on the arcade shell.
            ushort last=strip[strip.Count-1];
            if ((strip.Count&1)!=0) strip.Add(last);
            strip.AddRange(new ushort[]{last,a,a,b,c,d});
        }
        int end=indices+v.Count*Vertex;
        byte[] result=new byte[end+2*(faces.Count+strip.Count)];
        Buffer.BlockCopy(q,0,result,0,indices);
        Put(result,16,nv+v.Count); Put(result,20,faces.Count); Put(result,24,strip.Count);
        Put(result,53,faces.Count); Put(result,57,faces.Count/3); Put(result,73,nv+v.Count);
        Put(result,81,strip.Count); Put(result,85,strip.Count-2);
        for(int i=0;i<v.Count;i+=4)
        {
            V n=V.Cross(v[i+1]-v[i],v[i+2]-v[i]).Unit();
            for(int j=0;j<4;j++)
            {
                int pos=indices+(i+j)*Vertex;
                Buffer.BlockCopy(q,start,result,pos,Vertex);
                Write(result,pos,v[i+j]-origin);
                Write(result,pos+28,n);
                Put(result,pos+48,(482f+2*(j&1))/512);
                Put(result,pos+52,(11f-2*(j>>1))/512);
            }
        }
        Buffer.BlockCopy(faces.ToArray(),0,result,end,2*faces.Count);
        Buffer.BlockCopy(strip.ToArray(),0,result,end+2*faces.Count,2*strip.Count);
        return result;
    }
}
