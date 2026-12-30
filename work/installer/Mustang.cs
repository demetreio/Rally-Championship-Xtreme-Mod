using System;
using System.IO;

internal sealed partial class Assets {
    // The local Stratos supplies Classic RWD running gear, crew, rig and cameras.
    // These are clean-input and generated-output hashes, never retail assets.
    static readonly string[,] MustangParts={
        {"Data/Cars/ford mustang65.rcx","0b53444ba9e4eb38a74883462d31b3c2df1ab891055b4b595f292646c466b860","8d2ee9faed2415b5ff66772bf493f4014d22abf50448c3269749e9dd0f4f7dce"},
        {"Data/Cars/ford mustang65_arcade.rcx","61a8383c8ca0dc49556f7fee313323b4c7ca5afa79e57d316fb36c0c7401656c","fd497784da6342944ca23b309748edf7fc7e8e12978ad22d25382e500dfd197d"},
        {"Data/CarStats/ford mustang65.cog","26bceb6953909517e9b6fc3b4b26d9558718742466b145f92d6873d5c0e2ccae","2fe958a90c89b5610ba03ecd005adee702d1605f72c91cd446f1d1e9b9077238"},
        {"Data/Outros/driver_ford mustang65.rcx","66cbcc786e409ea590facb0a46b5f20c86c0411febd2ae801b7ef56114e007bd","826d480c073a53490e249bf89184eeaaae0fc10936f407490a3ead82ac002190"},
        {"Data/Outros/codriver_ford mustang65.rcx","20f22c7d13d2b562019e3a07d2bed389407f9556310da76d2da35bf34685f537","a0343360fd4694663e239b0317180e7c297fd6aa121af6f38f3f0d50cf3b1f59"}
    };
    void EnableMustang(){
        for(int i=0;i<MustangParts.GetLength(0);i++)
            Files.Add(new FileSpec(MustangParts[i,0],null,MustangParts[i,2]){Mustang=true});
    }

    static void SetMustangPower(byte[] data,int offset){
        if(BitConverter.ToSingle(data,offset)!=1.15f)
            throw new InvalidDataException("Unexpected Classic engine power setting.");
        Buffer.BlockCopy(BitConverter.GetBytes(1.15f*271f/270f),0,data,offset,4);
    }

    static byte[] GenerateMustang(FileSpec f,string path){
        int i=0;
        while(i<MustangParts.GetLength(0) && MustangParts[i,0]!=f.Name)i++;
        string original=Path.Combine(Path.GetDirectoryName(path),Path.GetFileName(path).Replace("ford mustang65","lancia stratos"));
        if(i==MustangParts.GetLength(0) || !File.Exists(original) || Hash(original)!=MustangParts[i,1])
            throw new InvalidDataException("The Mustang needs the original "+Path.GetFileName(original)+". Restore the original car files or uncheck the Mustang.");
        byte[] data=File.ReadAllBytes(original);
        if(i!=2)return MustangMesh.Build(data,Path.GetFileNameWithoutExtension(original),i>2);
        SetMustangPower(data,0xc4);
        foreach(int at in new[]{0xe0,0xe4}){
            if(BitConverter.ToSingle(data,at)!=8500f)throw new InvalidDataException("Unexpected Classic RPM range.");
            Buffer.BlockCopy(BitConverter.GetBytes(6500f),0,data,at,4);
        }
        return data;
    }
}
