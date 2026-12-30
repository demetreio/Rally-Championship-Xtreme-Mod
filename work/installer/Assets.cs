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

[Flags]
public enum Parts {
    Core=0, Cars=1, Stages=2, Trees=4, FourK=8, Controls=16, Georgia=32, Impreza=64,
    Mustang=128, Recommended=Cars|Stages|Trees|FourK|Controls, All=Recommended|Georgia|Impreza|Mustang
}

internal static class Options {
    internal static void Validate(Parts choice){
        if((choice & ~Parts.All)!=0)
            throw new InvalidDataException("This version of setup cannot recognize every selected upgrade.");
        if(choice.HasFlag(Parts.Trees) && !choice.HasFlag(Parts.Stages))
            throw new InvalidDataException("Solid tree trunks require the stage scenery upgrade.");
    }
    internal static Parts Parse(string list){
        Parts choice=Parts.Core;
        foreach(string name in list.ToLowerInvariant().Split(',')){
            switch(name.Trim()){
            case "core": break;
            case "cars": choice|=Parts.Cars;break;
            case "stages": choice|=Parts.Stages;break;
            case "trees": choice|=Parts.Trees;break;
            case "4k": choice|=Parts.FourK;break;
            case "controls": choice|=Parts.Controls;break;
            case "georgia": choice|=Parts.Georgia;break;
            case "impreza": choice|=Parts.Impreza;break;
            case "mustang": choice|=Parts.Mustang;break;
            default: throw new ArgumentException("Unknown component: "+name);
            }
        }
        Validate(choice);
        return choice;
    }
    internal static int Megabytes(Parts choice){
        int space=50;
        if(choice.HasFlag(Parts.Cars))space+=650;
        if(choice.HasFlag(Parts.Stages))space+=choice.HasFlag(Parts.Trees)?1700:1450;
        if(choice.HasFlag(Parts.Georgia))space+=180;
        if(choice.HasFlag(Parts.Impreza))space+=20;
        if(choice.HasFlag(Parts.Mustang))space+=20;
        return space;
    }
    internal static string Space(Parts choice,long playerBytes=0){
        long mb=Megabytes(choice)+(playerBytes+999999)/1000000;
        return mb<1000 ? mb+" MB" : (mb/1000m).ToString("0.##",CultureInfo.InvariantCulture)+" GB";
    }
    // Both 29-car rosters use ID 28 for different cars. Keep each roster's
    // saves separate and use the same suffix in setup and both launchers.
    internal static string PlayerSuffix(bool impreza,bool mustang){
        if(mustang)return impreza?"30":"65";
        return impreza?"04":null;
    }
}

// Keep the release recipe separate from the player's files. Every resulting
// archive must match the verified reference, including its compressed data.
internal sealed partial class Assets : IDisposable {
    internal const string BaseHash="66bc16017420ccab8a88731023036ed90920f1dcd455255d973400288ff59a1c";
    // Retail and updated launchers have different layouts. Match the complete
    // input before choosing offsets for the renderer, course table or input loop.
    internal const string OriginalCD="efc94948966ffe14b5dcfef6ea2b712db6f1e817b044dd0823c7425fa231a355";
    static readonly Dictionary<string,string> classic=new Dictionary<string,string>{
        {OriginalCD,"22f9bfd3f1cac357ab31d53711fe9d5b41b736b2128b3274810fd12639701382"},
        {"522e21b77cbb89a927a8126776210baacb01b47d721c69ffdda53a7e5d70d971",
         "187505942197b9714b45cac566446d93d5aba70968eb1c90e6dbd40fc18fe0b8"},
        {"cb6064fa8b706cf1faaa2c0e28578d0dbdf1d8c0761b4d55783640ce717bcee7",
         "f54fc566de9738ba450354b2afd6201725355dcff490cc5e68d1e1184f05380a"},
        {"09d93800a96a322f62550264feffc42491c46664b0cccee2dc0c761286dff4b0",
         "767641534ec68c897049f22a52a2266237f85d539f7638f94f7b5154dc24f2f8"}
    };
    internal static bool Classic(string hash){return classic.ContainsKey(hash);}
    const string RetailKenya="6c986d5155ccddda7a5911e110383c528e7e0925ea8be43bdb683f21dd04899d";
    const string UpdatedKenya="5150fc84b7633cf7cf31d4c7cf845b1824126b3104ee858c5f9e15227ba89b05";
    internal void MatchEdition(Func<string,string> original){
        var level=Files.SingleOrDefault(f=>f.Name=="Data/Levels/Kenya2.rcx");
        if(level!=null && File.Exists(original(level.Name)) && Hash(original(level.Name))==RetailKenya)
            level.Before=RetailKenya;
    }
    internal class FileSpec {
        internal readonly string Name;
        internal string Before,After;
        internal int Config=-1,TreeMap=-1;
        internal string Template,MapHash;
        internal bool Optional,Impreza,Mustang;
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
    FileSpec georgiaTemplate;
    bool filtered,addImpreza,addMustang;
    internal void SelectParts(Parts parts,string georgiaManifest="manifest"){
        if(filtered)return; // Recover may run on the same instance after an interrupted swap.
        Options.Validate(parts);
        if(parts.HasFlag(Parts.Georgia))EnableGeorgia(georgiaManifest);
        if(parts.HasFlag(Parts.Trees))EnableSolidTrees();
        bool stages=parts.HasFlag(Parts.Stages);
        if(Georgian && !stages)
            georgiaTemplate=Files.Single(f=>f.Name=="Data/Levels/scottish2.rcx");
        Files.RemoveAll(f=>{
            if(f.Optional)return false;
            if(f.Name.StartsWith("Data/Cars/"))return !parts.HasFlag(Parts.Cars);
            if(f.Name.StartsWith("Data/Levels/"))return !stages;
            if(f.Name.StartsWith("Data/RCX-Grass/"))
                return !stages && !(Georgian && f.Name=="Data/RCX-Grass/woods.bin");
            return f.Name=="Rally4K.exe" && !parts.HasFlag(Parts.FourK);
        });
        // Add the new cars after filtering the optional HD texture jobs.
        addImpreza=parts.HasFlag(Parts.Impreza);
        addMustang=parts.HasFlag(Parts.Mustang);
        if(addImpreza)EnableImpreza();
        if(addMustang)EnableMustang();
        // Only cache materials that are actually used in this installation.
        uses.Clear();
        foreach(var file in Files.Concat(georgiaTemplate==null?new FileSpec[0]:new[]{georgiaTemplate}))
            foreach(var job in file.Jobs){
                int n;
                uses.TryGetValue(job[2],out n);
                uses[job[2]]=n+1;
            }
        filtered=true;
    }
    internal static byte[] NewConfig(){
        // Same initial graphics format as an initialized 32-bit game.
        var cfg=new byte[88];
        Put(cfg,0,BitConverter.GetBytes(12));
        Put(cfg,16,BitConverter.GetBytes(32));
        Put(cfg,20,BitConverter.GetBytes(60));
        Put(cfg,24,BitConverter.GetBytes(1));
        Put(cfg,40,BitConverter.GetBytes(1));
        Put(cfg,48,BitConverter.GetBytes(400));
        return cfg;
    }
    // Immediately after the native DirectInput poll both games call a no-op.
    // Leave the return instruction in place for other callers. Route only
    // this frame callback through the already installed renderer import.
    static byte[] ControllerCallback(bool retail){
        return retail ? new byte[]{0x6a,0xff,0xff,0x15,0x38,0x12,0x49,0,0xc3}
                      : new byte[]{0x6a,0xff,0xff,0x15,0x44,0x12,0x4a,0,0xc3};
    }
    static bool ControllerLayout(byte[] exe,bool retail,bool installed){
        int call=retail?0xec32:0x110d0, empty=retail?0x77ac0:0x45f80;
        int original=retail?770048:851968;
        if(exe.Length!=original){
            // A standalone car appends one PE section after the original sections.
            // Keep the Controls editor available for both extended launcher layouts.
            int section=retail?0x2c0:0x2e0;
            if(!installed || exe.Length<=original ||
               Encoding.ASCII.GetString(exe,section,8)!=".rcxcar\0" ||
               BitConverter.ToInt32(exe,section+20)!=original ||
               BitConverter.ToInt32(exe,section+16)!=exe.Length-original)return false;
        }
        if(exe[call]!=0xe8 || exe[empty]!=0xc3 ||
           BitConverter.ToInt32(exe,call+1)!=empty-(call+5)+(installed?1:0))return false;
        if(installed){
            var callback=ControllerCallback(retail);
            return exe.Skip(empty+1).Take(callback.Length).SequenceEqual(callback);
        }
        return exe[call-5]==0xe8 && BitConverter.ToInt32(exe,call-4)==(retail?0xda80:0xffd0)-call &&
               exe.Skip(empty+1).Take(15).All(b=>b==0x90);
    }
    internal static bool HasControls(byte[] exe){
        return ControllerLayout(exe,true,true) || ControllerLayout(exe,false,true);
    }
    static void AddControls(byte[] exe,bool retail){
        if(!ControllerLayout(exe,retail,false))throw new InvalidDataException("Unknown game input layout.");
        exe[retail?0xec33:0x110d1]++;
        Put(exe,retail?0x77ac1:0x45f81,ControllerCallback(retail));
        if(!HasControls(exe))throw new InvalidDataException("Controller callback verification failed.");
    }
    static void AddOriginalCourses(byte[] exe){
        // The original edition keeps its two unused Scottish records at
        // different addresses, but uses the same IDs and 60-byte stride.
        for(int i=0;i<2;i++){
            int record=0xa68a8+(16+i)*60, name=i==0?0xa739c:0xa7390;
            if(BitConverter.ToInt32(exe,record)!=16+i ||
               BitConverter.ToInt32(exe,record+4)!=0x400000+name ||
               Encoding.ASCII.GetString(exe,name,10)!=(i==0?"scottish5\0":"scottish6\0"))
                throw new InvalidDataException("Unknown original edition stage table.");
            Put(exe,name,Encoding.ASCII.GetBytes(i==0?"sabaduri1\0":"turtlelk2\0"));
            Put(exe,record+32,BitConverter.GetBytes(i==0?6.166f:2.562f));
        }
    }
    internal void SetDisplay(byte[] original,byte[] config,int width,int height,bool controls,bool tyrePlumes) {
        bool missing=config==null;
        if(missing)config=NewConfig();
        string launcherHash=Hash(original);
        bool retail=Classic(launcherHash);
        if((launcherHash!=BaseHash && !retail) ||
           config.Length!=88 || BitConverter.ToInt32(config,0)!=12)
            throw new InvalidDataException("Unsupported Rally.exe or Data\\xtreme.cfg. Choose the supported unmodified game folder.");
        if(width<1024 || height<720 || width>8192 || height>8192 || width<height)
            throw new InvalidDataException("Select a landscape desktop resolution of at least 1024 × 720.");
        foreach(var f in Files){
            if(f.Name=="Data/xtreme.cfg"){
                f.Before=missing?null:Hash(config);
                byte[] cfg=(byte[])config.Clone();
                Put(cfg,8,BitConverter.GetBytes(width));
                Put(cfg,12,BitConverter.GetBytes(height));
                Launchers.Add(f.Name,cfg);f.After=Hash(cfg);
            } else if(f.Name=="Rally.exe" || f.Name=="Rally4K.exe"){
                bool four=f.Name=="Rally4K.exe";
                byte[] exe=(byte[])original.Clone();
                if(!four)f.Before=launcherHash;
                if(retail){
                    // The full CD install has all of its media under Data. Only this
                    // exact build still queries the old drive label at startup.
                    // Continue at the first normal initialization call on both paths.
                    if(launcherHash==OriginalCD){
                        const int media=0xe8a6, init=0xe8b8;
                        if(exe[media]!=0xe8 || BitConverter.ToInt32(exe,media+1)!=0xe750-(media+5) ||
                           exe[init]!=0xe8)
                            throw new InvalidDataException("Unknown CD edition startup layout.");
                        exe[media]=0xe9;
                        Put(exe,media+1,BitConverter.GetBytes(init-(media+5)));
                    }
                    Put(exe,0x6127e,BitConverter.GetBytes(2000.0f));
                    Put(exe,0x912a0,BitConverter.GetBytes(four?16f/9:width/(float)height));
                    Put(exe,0x9569e,Encoding.ASCII.GetBytes("CreateRally8@4\0\0"));
                    Put(exe,0x956ae,Encoding.ASCII.GetBytes("rcx8.dll\0"));
                    if(four && Hash(exe)!=classic[launcherHash])
                        throw new InvalidDataException("Original edition 4K verification failed.");
                    if(Georgian)AddOriginalCourses(exe);
                    if(controls)AddControls(exe,true);
                    if(addImpreza || addMustang)exe=PatchCars(exe,addImpreza,addMustang);
                    Launchers.Add(f.Name,exe);
                    f.After=Hash(exe);
                    continue;
                }
                Put(exe,0x620cb,BitConverter.GetBytes(2000.0f));
                Put(exe,0xa12b0,BitConverter.GetBytes(four?16f/9:width/(float)height));
                Put(exe,0xa6116,Encoding.ASCII.GetBytes("CreateRally8@4\0\0"));
                Put(exe,0xa6126,Encoding.ASCII.GetBytes("rcx8.dll\0"));
                f.After=Hash(exe);
                if(four && f.After!="f4b6239992137f733aaa93e1aefe0d0821752fd1c5184b6df69e80c25c89ba7d")
                    throw new InvalidDataException("4K launcher verification failed.");
                if(!four && width==3440 && height==1440 && f.After!="783ec72b513781575d97f762995c72b9b1f03917df0189a442cf232b9e26321e")
                    throw new InvalidDataException("Ultrawide launcher verification failed.");
                if(Georgian){
                    Put(exe,0xb7c2c,Encoding.ASCII.GetBytes("sabaduri1\0"));
                    Put(exe,0xb74f8+32,BitConverter.GetBytes(6.166f));
                    if(!singleStage){
                        Put(exe,0xb7c20,Encoding.ASCII.GetBytes("turtlelk2\0"));
                        Put(exe,0xb74f8+60+32,BitConverter.GetBytes(2.562f));
                    }
                    f.After=Hash(exe);
                    if(four && f.After!=(singleStage?
                        "839da2d8908d218f676dd5dcd379a92b331dadf61241dda3041e3d5fe196febf":
                        "b6237b5fb7720ffdd2db170c8397494a82daf54c927b2758e4720d7bcfdb9129"))
                        throw new InvalidDataException("Georgian Rally launcher verification failed.");
                }
                if(controls){
                    AddControls(exe,false);
                    f.After=Hash(exe);
                    if(four || (width==3440 && height==1440)){
                        string expected=Georgian && !singleStage?
                            (four?"b3b5dfc7e89bd4639154b94a167f9ce5c089cd775d47fcce722915113b3408b3":
                                  "cea8b3112f069b7c9219e8d921c0f8358b2cb7a93669d246eb8fc2966c9a3646"):
                            Georgian?
                            (four?"273343fe5272778aa3ce542524aed707090d87ddf917d6d1e31c075c872ac084":
                                  "dfd2e66d404d26d1ea89fa4f01ac26c3ebd6240ef49f66282487258f2d3963f2"):
                            (four?"f5fa8e5ab4b7bbe4244cabefeb30c822ddde1d5860614a7509e3b649d10900e5":
                                  "e8b793c8dfe1730d1b5d6cfaec997e9a3dfa98353c9789bd40337058757e572c");
                        if(f.After!=expected)
                            throw new InvalidDataException("Controller launcher verification failed.");
                    }
                }
                if(tyrePlumes){
                    // The updated game uses this coefficient only for wheel dust
                    // and powder. Lifetime also sets plume radius. Keep the low
                    // speed base, emission RNG and shared smoke texture intact.
                    if(BitConverter.ToSingle(exe,0xa1d18)!=2.8f ||
                       BitConverter.ToInt32(exe,0x70bfd)!=0x4a1d18)
                        throw new InvalidDataException("Unknown tyre particle layout.");
                    Put(exe,0xa1d18,BitConverter.GetBytes(3.6f));
                }
                if(addImpreza || addMustang)exe=PatchCars(exe,addImpreza,addMustang);
                Launchers.Add(f.Name,exe);
                f.After=Hash(exe);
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
        if(f.Impreza)return GenerateImpreza(f,path);
        if(f.Mustang)return GenerateMustang(f,path);
        if(f.Optional)return StageFile(f,path,staged);
        if(f.Name=="Data/RCX-Grass/woods.bin"){
            using(var src=new MemoryStream(Get("trees.png")))using(var dst=new MemoryStream()){
                WoodMaterials.Write(src,dst);return dst.ToArray();
            }
        }
        if(f.Name.StartsWith("Data/RCX-Grass/"))return Get(f.Name);
        byte[] source=File.ReadAllBytes(path);
        if(f.Before==RetailKenya){
            // The two verified Kenya 2 inputs differ by one object placement.
            // Normalize only this private build buffer. Keep the exact backup.
            if(Hash(source)!=RetailKenya)throw new InvalidDataException("Kenya 2 changed during installation.");
            source[0x56068d]=0x63;
            if(Hash(source)!=UpdatedKenya)throw new InvalidDataException("Unexpected Kenya 2 archive.");
        }
        var archive=new RcxArchive(source);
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
        byte[] hd=archive.Build(updates);
        return f.TreeMap>=0?WithTrunks(f,hd):hd;
    }
    public void Dispose(){if(solid!=null)solid.Dispose();if(georgia!=null)georgia.Dispose();zip.Dispose();}
}
