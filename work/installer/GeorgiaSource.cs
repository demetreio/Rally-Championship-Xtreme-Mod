#if BUILD_TEMPLATE
using System;
using System.IO;
using System.Linq;

// Development only. Make exactly the same reference files that the installer
// will have staged, without installing anything or archiving a player's game.
static class GeorgiaSource {
    public static void Main(string[] args) {
        using(var assets=new Assets()) {
            assets.LoadMaterials();
            var paths=args.Length==3 && args[2]=="--levels"
                ? assets.Files.Where(f=>f.Name.StartsWith("Data/Levels/")).Select(f=>f.Name)
                : new[]{"Data/Levels/scottish2.rcx","Data/RCX-Grass/woods.bin","Data/RCX-Grass/stages.bin"};
            foreach(string path in paths) {
                var file=assets.Files.Single(f=>f.Name==path);
                string original=Path.Combine(args[0],path);
                if(file.Before!=null && Assets.Hash(original)!=file.Before)
                    throw new InvalidDataException("Unexpected original "+path);
                byte[] data=assets.Generate(file,original);
                if(Assets.Hash(data)!=file.After)throw new InvalidDataException("Unexpected build of "+path);
                string dst=Path.Combine(args[1],path);
                Directory.CreateDirectory(Path.GetDirectoryName(dst));
                File.WriteAllBytes(dst,data);
                Console.WriteLine("Verified "+path);
            }
        }
    }
}
#endif
