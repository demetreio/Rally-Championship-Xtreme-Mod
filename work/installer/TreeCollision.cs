using System;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Reflection;
using System.Text;

// Applies after the original HD recipe has been verified. Replacing only the
// map entry keeps every other file in the player's rebuilt archive intact.
internal sealed partial class Assets {
    ZipArchive solid;
    internal void EnableSolidTrees(){
        if(solid!=null)return;
        var stream=Assembly.GetExecutingAssembly().GetManifestResourceStream("collisions");
        if(stream==null || Hash(stream)!=Release.Collisions)
            throw new InvalidDataException("The tree collision data is missing or damaged.");
        stream.Position=0;
        solid=new ZipArchive(stream,ZipArchiveMode.Read,false);
        foreach(string row in Encoding.ASCII.GetString(Get("manifest",solid)).Split('\n')){
            var p=row.Split('\t');
            if(p.Length!=5 || !p[0].StartsWith("Data/Levels/"))
                throw new InvalidDataException("Invalid tree collision record.");
            var f=Files.Single(x=>x.Name==p[0] && !x.Optional);
            if(f.TreeMap>=0 || f.After!=p[2])throw new InvalidDataException("Wrong tree collision template.");
            f.TreeMap=int.Parse(p[1]); f.Template=f.After; f.After=p[3]; f.MapHash=p[4];
        }
        if(Files.Count(x=>x.TreeMap>=0)!=37)
            throw new InvalidDataException("Incomplete tree collision data.");
    }

    // Shore and farm clearings changed the tree positions in separate builds.
    // Always check the older placement files on restore, but use the older
    // level hashes only if the player also installed solid trunks.
    internal void UseLegacyWoodlandHashes(Version version){
        string name=version<new Version(3,3,0)?"woodland-3.2.7.tsv":"woodland-3.3.0.tsv";
        var hashes=Encoding.ASCII.GetString(Get(name)).Split('\n')
            .Select(row=>row.Split('\t')).ToDictionary(p=>p[0],p=>p[1]);
        if(hashes.Count!=61)throw new InvalidDataException("Incomplete legacy woodland manifest.");
        foreach(var f in Files){
            if(f.TreeMap>=0 || (!f.Optional && f.Name.EndsWith(".woods",StringComparison.Ordinal)))
                f.After=hashes[f.Name];
        }
    }

    // Consume every original section once. A negative size indicates that
    // existing fields need a difference mask, e.g. rebased material indices.
    static byte[] ExpandMap(byte[] source,byte[] edits){
        using(var reader=new BinaryReader(new MemoryStream(edits,false))){
            int size=reader.ReadInt32();
            if(size<source.Length || size>100000000)throw new InvalidDataException("Bad tree map size.");
            var output=new byte[size];
            int old=0,pos=0;
            while(pos<size){
                int code=reader.ReadInt32(),n=Math.Abs(code),added=reader.ReadInt32();
                if(n>source.Length-old || n>size-pos || added<0 || added>size-pos-n || n+added==0)
                    throw new InvalidDataException("Bad collision section.");
                if(code<0){
                    if(reader.Read(output,pos,n)!=n)throw new EndOfStreamException();
                    for(int i=0;i<n;i++)output[pos+i]^=source[old+i];
                }else Buffer.BlockCopy(source,old,output,pos,n);
                old+=n;pos+=n;
                if(reader.Read(output,pos,added)!=added)throw new EndOfStreamException();
                pos+=added;
            }
            if(old!=source.Length || reader.BaseStream.Position!=edits.Length)
                throw new InvalidDataException("Incomplete tree edits.");
            return output;
        }
    }

    byte[] WithTrunks(FileSpec f,byte[] template){
        if(Hash(template)!=f.Template)throw new InvalidDataException("Unexpected stage template "+f.Name);
        var archive=new RcxArchive(template);
        byte[] map=ExpandMap(archive.Read(f.TreeMap),Get(f.Name,solid));
        if(Hash(map)!=f.MapHash)throw new InvalidDataException("Tree verification failed for "+f.Name);
        return archive.Build(new System.Collections.Generic.Dictionary<int,byte[]>{{f.TreeMap,map}});
    }
}
