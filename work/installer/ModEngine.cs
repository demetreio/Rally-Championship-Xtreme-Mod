using System;
using System.IO;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.Linq;
using System.Threading;
using System.Windows.Forms;

// Generate everything before switching any files. All moves stay on the
// game volume, so originals keep their own ownership and access rules.
public sealed class ModEngine {
    const string Backup="RCX Graphics Backup";
    const string LegacyBase="RCX 2.4";
    const string TreesBase="RCX 2.5.1";
    const string TreesGeorgia="RCX 2.5.1 Georgia";
    const string Version="RCX 2.6.0";
    const string LegacyGeorgia="RCX 2.5 Georgia";
    const string GeorgiaVersion="RCX 2.6.0 Georgia";
    static bool IsGeorgia(string version){
        return version==GeorgiaVersion || version==TreesGeorgia || version==LegacyGeorgia;
    }
    const string Modular="RCX 3.0";
    const string ImprezaVersion="RCX 3.4.0";
    const string MustangPreviewVersion="RCX 3.5.0";
    const string CabinPreviewVersion="RCX 3.5.1";
    const string MustangVersion="RCX 3.5.2";
    const string CurrentVersion="RCX 3.6.0";
    // Keep the installed file list and hashes specific to each release.
    // Before 3.2.7 non-Georgian setups shared the 3.0 stamp. All new
    // setups need a version so restore can reproduce both launcher layouts.
    static readonly Dictionary<string,string> ModularManifests=new Dictionary<string,string>{
        {Modular,"legacy"},
        {"RCX 3.1","previous"},
        {"RCX 3.2","previous32"},
        {"RCX 3.2.1","previous321"},
        {"RCX 3.2.2","previous322"},
        {"RCX 3.2.3","previous323"},
        {"RCX 3.2.4","previous324"},
        {"RCX 3.2.5","previous325"},
        {"RCX 3.2.6","previous326"},
        {"RCX 3.2.7","previous327"},
        {"RCX 3.3.0","previous330"},
        {"RCX 3.3.1","manifest"},
        {"RCX 3.3.2","manifest"},
        {"RCX 3.3.3","manifest"},
        {"RCX 3.3.4","manifest"},
        {"RCX 3.3.5","manifest"},
        {ImprezaVersion,"manifest"},
        {MustangPreviewVersion,"manifest"},
        {CabinPreviewVersion,"manifest"},
        {MustangVersion,"manifest"},
        {CurrentVersion,"manifest"}
    };
    static Parts ReadParts(string[] stamp){
        int value;
        if(stamp.Length!=6 || !Int32.TryParse(stamp[5],out value))
            throw new InvalidDataException("This backup has no valid component list.");
        var parts=(Parts)value;
        bool supportsMustang=stamp[0]==CurrentVersion || stamp[0]==MustangVersion ||
                             stamp[0]==CabinPreviewVersion || stamp[0]==MustangPreviewVersion;
        if(!supportsMustang && (parts.HasFlag(Parts.Mustang) ||
           (parts.HasFlag(Parts.Impreza) && stamp[0]!=ImprezaVersion)))
            throw new InvalidDataException("Unexpected car upgrade in an older backup.");
        Options.Validate(parts);
        return parts;
    }
    static Size GameResolution(string root, string[] stamp){
        // The game reads xtreme.cfg at launch. The desktop may have changed since setup.
        int width, height;
        try {
            using(var file=File.OpenRead(Path.Combine(root,@"Data\xtreme.cfg")))
            using(var reader=new BinaryReader(file)){
                if(file.Length==88 && reader.ReadInt32()==12){
                    file.Position=8;
                    width=reader.ReadInt32();
                    height=reader.ReadInt32();
                    if(width>0 && height>0)return new Size(width,height);
                }
            }
        } catch(IOException){} catch(UnauthorizedAccessException){}
        // Keep restore available if the game settings are missing or locked.
        if(stamp.Length>=3 && Int32.TryParse(stamp[1],out width) && Int32.TryParse(stamp[2],out height)
           && width>0 && height>0)return new Size(width,height);
        return Size.Empty;
    }
    public static Parts Installed(string root, out Size resolution){
        string marker=Path.Combine(root,Backup,"Installed.txt");
        string[] stamp=File.ReadAllLines(marker);
        if(stamp.Length==0)throw new InvalidDataException("The backup record is empty.");
        resolution=GameResolution(root,stamp);
        if(ModularManifests.ContainsKey(stamp[0]))return ReadParts(stamp);
        var parts=Parts.Cars|Parts.Stages|Parts.FourK;
        if(IsGeorgia(stamp[0]))parts|=Parts.Georgia;
        if(stamp[0]==Version || stamp[0]==GeorgiaVersion)parts|=Parts.Controls|Parts.Trees;
        if(stamp[0]==TreesBase || stamp[0]==TreesGeorgia)parts|=Parts.Trees;
        return parts;
    }
    public static string Discover(string directory){
        if(!Directory.Exists(directory) || Mode(directory)!="missing")return directory;
        // Don't guess between installations, scan drives, or follow junctions.
        try{
            var matches=new DirectoryInfo(directory).EnumerateDirectories()
                .Where(d=>(d.Attributes & FileAttributes.ReparsePoint)==0 &&
                    !d.Name.Equals(Backup,StringComparison.OrdinalIgnoreCase) &&
                    Directory.Exists(Path.Combine(d.FullName,"Data")) &&
                    // The launcher can be temporarily absent between backup and replacement.
                    Mode(d.FullName)!="missing")
                .Take(2).ToArray();
            if(matches.Length==1)return matches[0].FullName;
        }catch(UnauthorizedAccessException){} catch(IOException){}
        return directory;
    }
    public static string Inspect(string folder,out bool classic){
        bool cd;
        return Inspect(folder,out classic,out cd);
    }
    internal static string Inspect(string folder,out bool classic,out bool cd){
        classic=cd=false;
        try{
            string exe=Path.Combine(folder,"Rally.exe");
            if(!File.Exists(exe))return "Extract the game first and select its Rally.exe.";
            foreach(string item in new[]{@"Data\Cars",@"Data\Levels"})
                if(!Directory.Exists(Path.Combine(folder,item)))return "Missing "+item+". Extract the full game folder.";
            if(!File.Exists(Path.Combine(folder,"Mss32.dll")))return "Missing Mss32.dll. Extract the full game with its audio files.";
            if(new FileInfo(exe).Length<=1000000){
                string hash=Assets.Hash(exe);
                classic=Assets.Classic(hash);
                cd=hash==Assets.OriginalCD;
                if(hash==Assets.BaseHash || classic)return null;
            }
            return "Unsupported Rally.exe. Select a clean, compatible game folder. See the installation guide for supported versions.";
        }catch(IOException e){return e.Message;}catch(UnauthorizedAccessException e){return e.Message;}
    }
    const string LegacyRenderer="9ea89c14b81ce13147b6d65862af3630df20e949d2c0384ee6455af42e8dd361";
    readonly string root,store,staged,saved;
    readonly Action<int,string> progress;
    public ModEngine(string folder,Action<int,string> notify) {
        root=Path.GetFullPath(folder);
        store=Path.Combine(root,Backup);
        staged=Path.Combine(store,"Pending");
        saved=Path.Combine(store,"Original");
        progress=notify;
    }
    public static string Mode(string root) {
        string folder=Path.Combine(root,Backup);
        if(File.Exists(Path.Combine(folder,"Installed.txt")))return "installed";
        if(File.Exists(Path.Combine(folder,"Prepared.txt")) || File.Exists(Path.Combine(folder,"Building.txt")))
            return "interrupted";
        return File.Exists(Path.Combine(root,"Rally.exe"))?"ready":"missing";
    }
    static string At(string folder,Assets.FileSpec f) {return Path.Combine(folder,f.Name.Replace('/','\\'));}
    static void Require(bool ok,string message) {if(!ok)throw new IOException(message);}
    static void NoLink(string path) {
        try {
            Require((File.GetAttributes(path)&FileAttributes.ReparsePoint)==0,
                    "Setup cannot change a linked file or folder. Please choose a local game folder.\n"+path);
        } catch(FileNotFoundException){} catch(DirectoryNotFoundException){}
    }
    static void Match(string file,string expected,string message) {
        Require(File.Exists(file) && Assets.Hash(file)==expected,message+"\n"+file);
    }
    static void Move(string from,string to) {
        try { File.Move(from,to); }
        catch(Exception e) {
            if(!(e is IOException || e is UnauthorizedAccessException))throw;
            throw new IOException("Could not move this file\n"+from+"\nTo\n"+to+"\n"+e.Message);
        }
    }
    static void Swap(string incoming,string live,string aside) {
        // File.Replace attempts to merge security descriptors, which can fail
        // on games copied from another Windows account. Neither move overwrites
        // a file. Prepared.txt lets Recover resume even between these moves.
        Move(live,aside);
        try { Move(incoming,live); }
        catch {
            if(!File.Exists(live))Move(aside,live);
            throw;
        }
    }
    static void NewFile(string path,byte[] content) {
        Directory.CreateDirectory(Path.GetDirectoryName(path));
        using(var s=new FileStream(path,FileMode.CreateNew,FileAccess.Write,FileShare.None)){
            s.Write(content,0,content.Length);s.Flush(true);
        }
    }
    static void Empty(string folder){
        if(Directory.Exists(folder) && !Directory.EnumerateFileSystemEntries(folder).Any())
            Directory.Delete(folder,false);
    }
    static void EmptyTree(string top){
        foreach(var dir in new[]{@"Data\RCX-Grass",@"Data\Cars",@"Data\CarStats",@"Data\Outros",
                                 @"Data\Levels",@"Data\Pacenotes",
                                 @"Data\FrontEnd\Tracks",@"Data\FrontEnd","Data"})
            Empty(Path.Combine(top,dir));
        Empty(top);
    }
    void CheckGame(){
        foreach(string name in new[]{"Rally","Rally4K"})
            foreach(var proc in Process.GetProcessesByName(name))
                using(proc){
                    string path=null;
                    try{path=proc.MainModule.FileName;}catch(InvalidOperationException){continue;}
                    catch(System.ComponentModel.Win32Exception){}
                    Require(path!=null && !String.Equals(Path.GetDirectoryName(path),root,StringComparison.OrdinalIgnoreCase),
                            "Close Rally Championship Xtreme in this folder and try again.");
                }
    }
    void SafePaths(Assets assets) {
        Require(root.Length<160 && !root.StartsWith(@"\\"),"Choose a local game folder with a shorter path.");
        NoLink(root);NoLink(store);
        foreach(string marker in new[]{"Installed.txt","Prepared.txt","Building.txt"})
            NoLink(Path.Combine(store,marker));
        foreach(string baseDir in new[]{root,staged,saved}){
            NoLink(baseDir);
            foreach(string sub in new[]{"Data",@"Data\Levels",@"Data\Cars",@"Data\RCX-Grass",
                                       @"Data\CarStats",@"Data\Outros",
                                       @"Data\Pacenotes",@"Data\FrontEnd",@"Data\FrontEnd\Tracks"})
                NoLink(Path.Combine(baseDir,sub));
            foreach(var f in assets.Files)NoLink(At(baseDir,f));
        }
    }
    void Originals(Assets assets) {
        foreach(var f in assets.Files) {
            var path=At(root,f);
            // Check every donor before building the more expensive scenery.
            // A restore must also work if these read-only inputs are missing.
            if(f.Impreza || f.Mustang){
                string source=Path.Combine(root,f.Mustang?f.Name.Replace("ford mustang65","lancia stratos"):
                                                         f.Name.Replace("impreza04","impreza01"));
                NoLink(source);
                string donor=f.Mustang?"The 1965 Mustang needs the original Lancia Stratos files. ":
                                       "The 2004 Impreza needs the original 2001 Impreza files. ";
                Require(File.Exists(source),donor+
                        "Choose a complete game folder or turn off the car upgrade.\n"+source);
            }
            if(f.Before==null)
                Require(!File.Exists(path) && !Directory.Exists(path),
                        "An existing mod or file is in the way. Choose the original game folder.\n"+path);
            else Match(path,f.Before,"This game file is missing, modified or from another release. Choose a matching original installation.");
        }
    }
    void Exclusive(bool restore,Parts choice){
        using(var guard=new Mutex(false,@"Local\RCXGraphicsSetup24")){
            bool locked=false;
            try {
                try {locked=guard.WaitOne(0);}catch(AbandonedMutexException){locked=true;}
                Require(locked,"Another copy of setup is already working. Please wait until it finishes.");
                CheckGame();
                progress(1,"Checking the setup package");
                using(var assets=new Assets()){
                    if(!restore)assets.SelectParts(choice);
                    SafePaths(assets);
                    if(restore)Recover(assets);
                    else Apply(assets,choice);
                }
            } finally {if(locked)guard.ReleaseMutex();}
        }
    }
    public void Install(Parts choice){Exclusive(false,choice);}
    public void Restore(){Exclusive(true,Parts.Core);}
    // Stock launchers cannot resolve the new car IDs. Always seed from stock
    // and copy missing files only, outside the restore inventory.
    // The dry pass counts the additional space before any setup work starts.
    long PlayerProgress(string suffix,bool copy){
        string data=Path.Combine(root,"Data");
        string temp=copy?Path.Combine(staged,"PlayerData.tmp"):null;
        checked{
            return SeedFolder(Path.Combine(data,"SavedGames"),Path.Combine(data,"Saved"+suffix),temp)
                + SeedFolder(Path.Combine(data,"Profiles"),Path.Combine(data,"Garage"+suffix),temp)
                + SeedFolder(Path.Combine(data,"Replays"),Path.Combine(data,"Clips"+suffix),temp)
                + SeedFile(Path.Combine(data,"RallyRecords.dat"),Path.Combine(data,"Rally"+suffix+".dat"),temp)
                + SeedFile(Path.Combine(data,"TrackRecords.dat"),Path.Combine(data,"Track"+suffix+".dat"),temp)
                + SeedFile(Path.Combine(data,"GlobalData.dat"),Path.Combine(data,"Global"+suffix+".dat"),temp)
                + SeedFile(Path.Combine(data,"TrackTimes.dat"),Path.Combine(data,"Times"+suffix+".dat"),temp);
        }
    }
    static long SeedFolder(string source,string target,string temp){
        NoLink(source);NoLink(target);
        Require(!File.Exists(source) && !File.Exists(target),"Expected player data folders.\n"+source+"\n"+target);
        if(temp!=null)Directory.CreateDirectory(target);
        if(!Directory.Exists(source))return 0;
        long bytes=0;
        // Enumerate one level at a time so no linked subfolder is visited.
        foreach(var entry in Directory.EnumerateFileSystemEntries(source)){
            NoLink(entry);
            string dest=Path.Combine(target,Path.GetFileName(entry));
            bytes=checked(bytes+(Directory.Exists(entry)?SeedFolder(entry,dest,temp):SeedFile(entry,dest,temp)));
        }
        return bytes;
    }
    static long SeedFile(string source,string target,string temp){
        NoLink(source);NoLink(target);
        Require(!Directory.Exists(source) && !Directory.Exists(target),"Expected player data files.\n"+source+"\n"+target);
        if(!File.Exists(source) || File.Exists(target))return 0;
        if(temp==null)return new FileInfo(source).Length;
        // A crash must never leave a partial save that a later setup skips.
        using(var input=File.OpenRead(source))
        using(var output=new FileStream(temp,FileMode.CreateNew,FileAccess.Write,FileShare.None)){
            input.CopyTo(output);
            output.Flush(true);
        }
        Move(temp,target);
        return 0;
    }
    void Apply(Assets a,Parts choice){
        Require(!Directory.Exists(store) && !File.Exists(store),
                "A backup already exists. Reopen setup and use Restore original before installing again.");
        Require(!Directory.Exists(Path.Combine(root,@"Data\RCX-Grass")),
                "This game folder already contains mod scenery. Choose your original installation.");
        string launcher=Path.Combine(root,"Rally.exe"),settings=Path.Combine(root,@"Data\xtreme.cfg");
        bool classic;
        string error=Inspect(root,out classic);
        Require(error==null,error);
        Require(!File.Exists(settings) || new FileInfo(settings).Length==88,
                @"Data\xtreme.cfg has an unknown format. Keep a copy and select a clean game folder.");
        var size=Screen.PrimaryScreen.Bounds;
        byte[] cfg=File.Exists(settings)?File.ReadAllBytes(settings):null;
        a.SetDisplay(File.ReadAllBytes(launcher),cfg,size.Width,size.Height,choice.HasFlag(Parts.Controls),tyrePlumes:true);
        a.MatchEdition(name=>Path.Combine(root,name));
        progress(3,"Verifying the selected game files");
        Originals(a);
        string suffix=Options.PlayerSuffix(choice.HasFlag(Parts.Impreza),choice.HasFlag(Parts.Mustang));
        long playerBytes=suffix!=null?PlayerProgress(suffix,false):0;
        Require(new DriveInfo(Path.GetPathRoot(root)).AvailableFreeSpace>=Options.Megabytes(choice)*1000000L+playerBytes,
                "Please free at least "+Options.Space(choice,playerBytes)+" on the game drive and try again.");
        string building=Path.Combine(store,"Building.txt"),prepared=Path.Combine(store,"Prepared.txt");
        string stamp=CurrentVersion+"\n"+size.Width+"\n"+size.Height+"\n"+(cfg==null?"-":Assets.Hash(cfg))+"\n"+
                     a.Files.Single(f=>f.Name=="rcx8.dll").After+"\n"+(int)choice+"\n";
        NewFile(building,System.Text.Encoding.ASCII.GetBytes(stamp));
        try {
            if((choice&(Parts.Stages|Parts.Georgia))!=0)a.LoadMaterials();
            int idx=0;
            foreach(var f in a.Files){
                int pc=6+idx*83/a.Files.Count;
                string status=f.Name.StartsWith("Data/Cars/")?"Rebuilding cars":
                    f.Name.StartsWith("Data/Levels/")?"Building stages":"Preparing files";
                if(f.Optional)status="Adding Georgian Rally";
                if(f.Impreza)status="Adding the 2004 Impreza";
                if(f.Mustang)status="Adding the 1965 Mustang";
                progress(pc,status+"  /  "+Path.GetFileName(f.Name));
                byte[] bytes=a.Generate(f,At(root,f),staged);
                string path=At(staged,f);
                NewFile(path,bytes);
                Match(path,f.After,"Setup stopped because file verification failed.");
                idx++;
            }
            progress(90,"Rechecking the game before switching files");
            SafePaths(a);Originals(a);CheckGame();
            if(suffix!=null){
                progress(90,"Preparing separate saves, profiles, records and replays");
                PlayerProgress(suffix,true);
                CheckGame();
            }
            Move(building,prepared);
            idx=0;
            foreach(var f in a.Files){
                string path=At(root,f),original=At(saved,f);
                Directory.CreateDirectory(Path.GetDirectoryName(path));
                if(f.Before!=null) {
                    Directory.CreateDirectory(Path.GetDirectoryName(original));
                    Swap(At(staged,f),path,original);
                    Match(original,f.Before,"Unexpected change to the original file.");
                } else Move(At(staged,f),path);
                Match(path,f.After,"Error while installing a graphics file.");
                if(idx++%4==0)progress(91+8*idx/a.Files.Count,"Backing up and applying the graphics mod");
            }
            EmptyTree(staged);
            Move(prepared,Path.Combine(store,"Installed.txt"));
        } catch(Exception problem){
            try { Recover(a); }
            catch(Exception undo){
                throw new IOException("Setup stopped. Reopen it and restore the backup before playing.\n"+
                    problem.GetBaseException().Message+"\n"+undo.GetBaseException().Message);
            }
            throw new IOException("Setup stopped and the original game is intact.\n"+problem.GetBaseException().Message);
        }
        progress(100,"Installed");
    }
    void Recover(Assets a){
        string installed=Path.Combine(store,"Installed.txt"),prepared=Path.Combine(store,"Prepared.txt"),
               building=Path.Combine(store,"Building.txt");
        bool complete=File.Exists(installed),inProgress=File.Exists(prepared);
        string marker=complete?installed:inProgress?prepared:building;
        Require(File.Exists(marker),"There is no backup for this installation.");
        string[] stamp=File.ReadAllLines(marker);
        string manifest=null;
        bool modular=stamp.Length==6 && ModularManifests.TryGetValue(stamp[0],out manifest);
        Require(modular || ((stamp.Length==4 || stamp.Length==5) && stamp[0]==LegacyBase) ||
                (stamp.Length==5 && (stamp[0]==Version || stamp[0]==TreesBase)) ||
                (stamp.Length==5 && IsGeorgia(stamp[0])),
                "This backup was made by a different version of setup.");
        Parts choice=modular?ReadParts(stamp):Parts.Core;
        if(modular)a.SelectParts(choice,manifest);
        else if(IsGeorgia(stamp[0]))a.EnableGeorgia("legacy");
        if((stamp[0]==MustangPreviewVersion || stamp[0]==CabinPreviewVersion) && choice.HasFlag(Parts.Mustang)){
            // Each preview generated different body and cockpit archives.
            bool first=stamp[0]==MustangPreviewVersion;
            a.Files.Single(f=>f.Name=="Data/Cars/ford mustang65.rcx").After=first?
                "0111ee3b415e742fa41b5c5544cac3eaf0fc09b2ecea3e9a96343fecd79725a6":
                "a4cd4ddc772e5b4f974d2d5523625cc1a2e343fa2cad1c965e2d77b506961d9c";
            a.Files.Single(f=>f.Name=="Data/Cars/ford mustang65_arcade.rcx").After=first?
                "884181df0cc0bb66f2823dd9f65aed83d0f98f818ed0abf246ef6c238fd912c3":
                "7c53fdb52f92ef8b7b3e30af525f2d6d81abc2317a6db72d9dbb0b4cf7cd47d7";
        }
        bool controls=modular?choice.HasFlag(Parts.Controls):stamp[0]==Version || stamp[0]==GeorgiaVersion;
        if(!modular && (controls || stamp[0]==TreesBase || stamp[0]==TreesGeorgia))a.EnableSolidTrees();
        if(stamp[0]==LegacyGeorgia){
            // Preserve strict restore checks for the four stage files changed since setup 2.5.0.
            a.Files.Single(f=>f.Name=="Data/Levels/sabaduri1.rcx").After=
                "75313becb0712024e89d137040094561ff775e34317eaf0bf238c0cf118a69cd";
            a.Files.Single(f=>f.Name=="Data/FrontEnd/Tracks/RallyGeorgia.tex").After=
                "fea09fc4155d65e8ad1fae0c89ec800db5d9ecd210a8511c515d90c0fd80721c";
            a.Files.Single(f=>f.Name=="Data/FrontEnd/stagegeo 1.tex").After=
                "dab5cdeb6bca299fee84c30505b3e2d8c28b967c6e4ddee9d078da21671e0385";
            a.Files.Single(f=>f.Name=="Data/FrontEnd/stagegeo 2.tex").After=
                "a8f441d3a50a8b50e4daf9f6bcd025d343159701a103007024c8050aa1f0c868";
        }
        SafePaths(a);
        if(complete || inProgress){
            progress(5,"Checking the original backup");
            var installedVersion=modular?new System.Version(stamp[0].Substring(4)):new System.Version(2,0);
            if(installedVersion<new System.Version(3,3,1) && (!modular || choice.HasFlag(Parts.Stages)))
                a.UseLegacyWoodlandHashes(installedVersion);
            // A rebuild can have a different DLL timestamp. Verify against
            // the installed build, including the original four-line release.
            var renderer=a.Files.Single(f=>f.Name=="rcx8.dll");
            renderer.After=stamp.Length==4?LegacyRenderer:stamp[4];
            Require(renderer.After.Length==64 && renderer.After.All(Uri.IsHexDigit),
                    "The renderer checksum in this backup is invalid.");
            // If interrupted partway through switching files, an original
            // can still be in the live directory instead of the backup.
            if(a.Launchers.Count==2){
                Func<string,string> find=name=>File.Exists(Path.Combine(saved,name))?
                        Path.Combine(saved,name):Path.Combine(root,name);
                if(modular)a.MatchEdition(find);
                byte[] cfg=modular && stamp[3]=="-"?null:File.ReadAllBytes(find(@"Data\xtreme.cfg"));
                Require(cfg==null || Assets.Hash(cfg)==stamp[3],"The backed up display settings have changed.");
                bool tyrePlumes=installedVersion>=new System.Version(3,2,7);
                a.SetDisplay(File.ReadAllBytes(find("Rally.exe")),cfg,int.Parse(stamp[1]),int.Parse(stamp[2]),controls,tyrePlumes);
            }
            var undo=new List<Assets.FileSpec>();
            foreach(var f in a.Files){
                string path=At(root,f),copy=At(saved,f);
                if(f.Before!=null && !File.Exists(copy)){
                    Match(path,f.Before,"An original file could not be verified. Your backup has been kept.");
                    continue;
                }
                if(f.Before!=null)Match(copy,f.Before,"An original file in the backup has changed.");
                if(File.Exists(path)) {
                    // The game can rewrite its settings. Restore the exact
                    // original configuration while leaving all save data alone.
                    if(f.Name!="Data/xtreme.cfg" && f.Name!="Data/RCX-Graphics.ini")
                        Match(path,f.After,"A protected file has changed since installation. Move it aside and retry Restore.");
                    Require(!File.Exists(At(staged,f)),"A pending file conflicts with this restore. The backup was kept.");
                }
                undo.Add(f);
            }
            CheckGame();
            if(complete)Move(installed,prepared);
            int i=0;
            foreach(var f in undo){
                string path=At(root,f),trash=At(staged,f);
                Directory.CreateDirectory(Path.GetDirectoryName(trash));
                if(f.Before!=null){
                    if(File.Exists(path))Swap(At(saved,f),path,trash);
                    else Move(At(saved,f),path);
                    Match(path,f.Before,"Restore verification failed.");
                } else if(File.Exists(path))Move(path,trash);
                if(i++%4==0)progress(20+70*i/undo.Count,"Restoring the original game files");
            }
            Empty(Path.Combine(root,@"Data\RCX-Grass"));
            Move(prepared,building);
        }
        progress(95,"Removing temporary setup files");
        foreach(var f in a.Files){
            string temp=At(staged,f);
            if(File.Exists(temp))File.Delete(temp);
        }
        if((choice&(Parts.Impreza|Parts.Mustang))!=0){
            string temp=Path.Combine(staged,"PlayerData.tmp");
            NoLink(temp);
            if(File.Exists(temp))File.Delete(temp);
        }
        EmptyTree(staged);EmptyTree(saved);
        File.Delete(building);Empty(store);
        progress(100,"Original files restored");
    }
}
