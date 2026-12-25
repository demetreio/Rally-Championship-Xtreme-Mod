using System;
using System.IO;
using System.IO.Compression;
using System.Collections.Generic;
using System.Globalization;
using System.Linq;
using System.Reflection;
using System.Security.Cryptography;
using System.Text;
using System.Threading.Tasks;

// Keep the release recipe separate from the player's files. Every resulting
// archive must match the verified reference, including its compressed data.
internal sealed partial class Assets : IDisposable {
    internal const string BaseHash="66bc16017420ccab8a88731023036ed90920f1dcd455255d973400288ff59a1c";
    internal class FileSpec {
        internal readonly string Name;
        internal string Before,After;
        internal int Config=-1;
        internal bool Optional;
        internal readonly List<string[]> Jobs=new List<string[]>();
        internal FileSpec(string name,string before,string after) {
            Name=name;Before=before;After=after;
        }
    }
    internal readonly List<FileSpec> Files=new List<FileSpec>();
    internal readonly Dictionary<string,byte[]> Launchers=new Dictionary<string,byte[]>();
    readonly Dictionary<string,byte[]> cache=new Dictionary<string,byte[]>();
    readonly Dictionary<string,int> uses=new Dictionary<string,int>();
    readonly ZipArchive zip;

    static string Hex(byte[] value) { return BitConverter.ToString(value).Replace("-","").ToLowerInvariant(); }
    internal static string Hash(Stream stream) {
        using(var sha=new SHA256CryptoServiceProvider())return Hex(sha.ComputeHash(stream));
    }
    internal static string Hash(byte[] bytes) {using(var s=new MemoryStream(bytes,false))return Hash(s);}
    internal static string Hash(string path) {using(var s=File.OpenRead(path))return Hash(s);}
    byte[] Get(string name,ZipArchive package=null) {
        var entry=(package??zip).GetEntry(name);
        if(entry==null)throw new InvalidDataException("Setup is missing "+name);
        using(var s=entry.Open())using(var buf=new MemoryStream((int)entry.Length)){
            s.CopyTo(buf);
            if(buf.Length!=entry.Length)throw new InvalidDataException("Incomplete data for "+name);
            return buf.ToArray();
        }
    }
    internal Assets(){
        var stream=Assembly.GetExecutingAssembly().GetManifestResourceStream("payload");
        if(stream==null || Hash(stream)!=Release.Hash)
            throw new InvalidDataException("The setup file is incomplete or damaged. Use a fresh copy.");
        stream.Position=0;
        zip=new ZipArchive(stream,ZipArchiveMode.Read,false);
        FileSpec current=null;
        foreach(string row in Encoding.ASCII.GetString(Get("recipe")).Split('\n')){
            if(row.Length==0)continue;
            string[] p=row.Split('\t');
            switch(p[0]){
            case "A":
                current=new FileSpec(p[1],p[2],p[3]);
                Files.Add(current);break;
            case "T":
                current.Jobs.Add(p);
                int n;
                uses.TryGetValue(p[2],out n);uses[p[2]]=n+1;break;
            case "C":current.Config=int.Parse(p[1]);break;
            case "G":Files.Add(new FileSpec(p[1],null,p[2]));break;
            default:throw new InvalidDataException("Unknown setup instruction.");
            }
        }
        if(Files.Count!=167)throw new InvalidDataException("Incomplete setup recipe.");
        foreach(string name in new[]{"Data/RCX-Graphics.ini","rcx8.dll"}){
            byte[] data=Get(name);
            Launchers.Add(name,data);
            Files.Add(new FileSpec(name,null,Hash(data)));
        }
        Files.Add(new FileSpec("Data/xtreme.cfg","",""));
        Files.Add(new FileSpec("Rally4K.exe",null,""));
        Files.Add(new FileSpec("Rally.exe",BaseHash,""));
    }
    internal void SetDisplay(byte[] original,byte[] config,int width,int height) {
        if(Hash(original)!=BaseHash || config.Length!=88 || BitConverter.ToInt32(config,0)!=12)
            throw new InvalidDataException("Unsupported Rally.exe or Data\\xtreme.cfg. Choose the supported unmodified game folder.");
        if(width<1024 || height<720 || width>8192 || height>8192 || width<height)
            throw new InvalidDataException("Select a landscape desktop resolution of at least 1024 × 720.");
        foreach(var f in Files){
            if(f.Name=="Data/xtreme.cfg"){
                f.Before=Hash(config);
                byte[] cfg=(byte[])config.Clone();
                Put(cfg,8,BitConverter.GetBytes(width));
                Put(cfg,12,BitConverter.GetBytes(height));
                Launchers.Add(f.Name,cfg);f.After=Hash(cfg);
            } else if(f.Name=="Rally.exe" || f.Name=="Rally4K.exe"){
                bool four=f.Name=="Rally4K.exe";
                byte[] exe=(byte[])original.Clone();
                Put(exe,0x620cb,BitConverter.GetBytes(2000.0f));
                Put(exe,0xa12b0,BitConverter.GetBytes(four?16f/9:width/(float)height));
                Put(exe,0xa6116,Encoding.ASCII.GetBytes("CreateRally8@4\0\0"));
                Put(exe,0xa6126,Encoding.ASCII.GetBytes("rcx8.dll\0"));
                Launchers.Add(f.Name,exe);f.After=Hash(exe);
                if(four && f.After!="f4b6239992137f733aaa93e1aefe0d0821752fd1c5184b6df69e80c25c89ba7d")
                    throw new InvalidDataException("4K launcher verification failed.");
                if(!four && width==3440 && height==1440 && f.After!="783ec72b513781575d97f762995c72b9b1f03917df0189a442cf232b9e26321e")
                    throw new InvalidDataException("Ultrawide launcher verification failed.");
                if(Georgian){
                    Put(exe,0xb7c2c,Encoding.ASCII.GetBytes("sabaduri1\0"));
                    Put(exe,0xb74f8+32,BitConverter.GetBytes(6.166f));
                    f.After=Hash(exe);
                    if(four && f.After!="839da2d8908d218f676dd5dcd379a92b331dadf61241dda3041e3d5fe196febf")
                        throw new InvalidDataException("Georgian Rally launcher verification failed.");
                }
            }
        }
    }
    static void Put(byte[] dest,int offset,byte[] bytes){Buffer.BlockCopy(bytes,0,dest,offset,bytes.Length);}
    internal void LoadMaterials() {
        using(var image=new MemoryStream(Get("ground.png")))RoadSurface.LoadSheet(image);
    }
    static byte[] Texture(byte[] input,string[] job) {
        string key=job[3];
        byte[] data=input;
        if(key.Length>0){
            data=job[4].Length>0?BuildTerrain.Transform(data,key,job[4]):BuildTextures.Transform(data,key);
            if(job[5].Length>0)data=BuildVegetation.Transform(data,key,job[5]);
        }
        if(job[6].Length>0){
            string[] args=job[6].Split('|');
            switch(args[0]){
            case "sky":data=Skyline.Transform(data,args.Skip(1).ToArray());break;
            case "leaf":data=LeafLitter.Transform(data,args.Skip(1).ToArray());break;
            case "road":
                data=RoadSurface.Transform(data,args[1],new RoadSurface.Job{kind=args[2],
                    metres=int.Parse(args[3]),scale=float.Parse(args[4],CultureInfo.InvariantCulture),large=args[5]=="1"});
                break;
            default:throw new InvalidDataException("Unknown material.");
            }
        }
        if(Hash(data)!=job[2])throw new InvalidDataException("Texture verification failed at entry "+job[1]+" ("+key+").");
        return data;
    }
    internal byte[] Generate(FileSpec f,string path,string staged=null) {
        if(Launchers.ContainsKey(f.Name))return Launchers[f.Name];
        if(f.Optional)return StageFile(f,path,staged);
        if(f.Name=="Data/RCX-Grass/woods.bin"){
            using(var src=new MemoryStream(Get("trees.png")))using(var dst=new MemoryStream()){
                WoodMaterials.Write(src,dst);return dst.ToArray();
            }
        }
        if(f.Name.StartsWith("Data/RCX-Grass/"))return Get(f.Name);
        var archive=new RcxArchive(File.ReadAllBytes(path));
        var pending=f.Jobs.Where(j=>!cache.ContainsKey(j[2])).GroupBy(j=>j[2]).Select(g=>g.First()).ToArray();
        var output=new byte[pending.Length][];
        Parallel.For(0,pending.Length,new ParallelOptions{MaxDegreeOfParallelism=6},i=>{
            string[] job=pending[i];
            output[i]=Texture(archive.Read(int.Parse(job[1])),job);
        });
        for(int i=0;i<output.Length;i++)cache.Add(pending[i][2],output[i]);
        var updates=new Dictionary<int,byte[]>();
        foreach(var job in f.Jobs){
            updates.Add(int.Parse(job[1]),cache[job[2]]);
            if(--uses[job[2]]==0)cache.Remove(job[2]);
        }
        if(f.Config>=0)updates.Add(f.Config,RcxArchive.ExtendCamera(archive.Read(f.Config)));
        return archive.Build(updates);
    }
    public void Dispose(){if(georgia!=null)georgia.Dispose();zip.Dispose();}
}
