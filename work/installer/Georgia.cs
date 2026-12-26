using System;
using System.IO;
using System.IO.Compression;
using System.Collections.Generic;
using System.Linq;
using System.Reflection;
using System.Text;

// Only unpack the extra data when the player chose Georgian Rally, or when
// the backup marker says this was a Georgian Rally installation.
internal sealed partial class Assets {
    ZipArchive georgia;
    internal bool Georgian {get{return georgia!=null;}}
    const string Course="Data/Levels/sabaduri1.rcx";
    const string Uphill="Data/Levels/turtlelk2.rcx";
    bool singleStage;
    byte[] stageSource;
    internal void EnableGeorgia(string manifest){
        if(Georgian)return;
        var stream=Assembly.GetExecutingAssembly().GetManifestResourceStream("georgia");
        if(stream==null || Hash(stream)!=Release.Georgia)
            throw new InvalidDataException("The Georgian Rally package is missing or damaged.");
        stream.Position=0;
        georgia=new ZipArchive(stream,ZipArchiveMode.Read,false);
        singleStage=manifest=="legacy";
        foreach(string row in Encoding.ASCII.GetString(Get(manifest,georgia)).Split('\n')){
            string[] p=row.Split('\t');
            if(p.Length!=3 || p[0].IndexOfAny(new[]{':','\\'})>=0 ||
               p[0].Split('/').Any(s=>s.Length==0 || s==".." || s=="."))
                throw new InvalidDataException("Invalid Georgian Rally manifest.");
            var f=Files.SingleOrDefault(x=>x.Name==p[0]);
            if(f!=null){
                if(f.Name!="rcx8.dll" && f.Name!="Data/RCX-Grass/stages.bin")
                    throw new InvalidDataException("Unexpected file conflict in Georgian Rally.");
                f.After=p[2];
                if(manifest=="manifest" && f.Name=="rcx8.dll")Launchers[f.Name]=Get(f.Name,georgia);
            }else{
                f=new FileSpec(p[0],p[1]=="-"?null:p[1],p[2]);
                Files.Add(f);
            }
            f.Optional=true;
        }
        if(Files.Count(x=>x.Optional)!=(singleStage?19:29) || !Files.Any(x=>x.Name==Course)
           || Files.Any(x=>x.Name==Uphill)==singleStage)
            throw new InvalidDataException("Incomplete Georgian Rally package.");
    }

    // Copy commands refer to the current decoded entry. A -1 offset supplies
    // new data. The installer checks the final file hash before any swap.
    static byte[] Patch(byte[] source,byte[] commands){
        using(var reader=new BinaryReader(new MemoryStream(commands,false))){
            int size=reader.ReadInt32();
            if(size<=0 || size>100000000)throw new InvalidDataException("Invalid stage file length.");
            byte[] result=new byte[size];
            for(int pos=0;pos<size;){
                int offset=reader.ReadInt32(),n=reader.ReadInt32();
                if(n<=0 || n>size-pos || offset< -1 || (offset>=0 && offset>source.Length-n))
                    throw new InvalidDataException("Invalid stage edit.");
                if(offset<0){
                    if(reader.Read(result,pos,n)!=n)throw new EndOfStreamException();
                }else Buffer.BlockCopy(source,offset,result,pos,n);
                pos+=n;
            }
            if(reader.BaseStream.Position!=reader.BaseStream.Length)
                throw new InvalidDataException("Unexpected trailing stage edits.");
            return result;
        }
    }

    byte[] StageFile(FileSpec f,string path,string staged){
        if(f.Name!=Course && f.Name!=Uphill){
            byte[] edits=Get(f.Name,georgia);
            return f.Before==null?edits:Patch(File.ReadAllBytes(path),edits);
        }
        // Reuse the already verified, staged Scottish 2 sky, models and
        // directory layout. This produces a separate archive with a new map.
        if(stageSource==null)stageSource=ReadStageTemplate(path,staged);
        string slot=Path.GetFileNameWithoutExtension(f.Name);
        string prefix="stage/"+slot+"/";
        var archive=new RcxArchive(stageSource);
        var changes=new Dictionary<int,byte[]>();
        foreach(string id in Encoding.ASCII.GetString(Get(prefix+"index",georgia)).Split('\n')){
            int index=int.Parse(id);
            changes.Add(index,Patch(archive.Read(index),Get(prefix+id,georgia)));
        }
        byte[] output=archive.Build(changes);
        int end=checked(12+296*BitConverter.ToInt32(output,8));
        byte[] before=Encoding.ASCII.GetBytes("scottish2"),after=Encoding.ASCII.GetBytes(slot);
        for(int p=12;p<=end-before.Length;p++){
            int i=0;
            while(i<before.Length && Char.ToLowerInvariant((char)output[p+i])==before[i])i++;
            if(i==before.Length)Put(output,p,after);
        }
        return output;
    }

    // Generate this exactly once. The material cache counts one template.
    byte[] ReadStageTemplate(string path,string staged){
        if(georgiaTemplate==null)return File.ReadAllBytes(Path.Combine(staged,@"Data\Levels\scottish2.rcx"));
        // A standalone Georgian stage needs the same verified template,
        // but must leave every stock level alone.
        string template=Path.Combine(Path.GetDirectoryName(path),"scottish2.rcx");
        if(Hash(template)!=georgiaTemplate.Before)
            throw new InvalidDataException("Georgian Rally needs the original scottish2.rcx.");
        byte[] source=Generate(georgiaTemplate,template);
        if(Hash(source)!=georgiaTemplate.After)
            throw new InvalidDataException("Could not verify the Georgian Rally stage template.");
        return source;
    }
}
