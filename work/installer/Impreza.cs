using System;
using System.IO;

internal sealed partial class Assets {
    // All five outputs are additive. Verify the player's original inputs
    // before decoding any meshes, independently of the HD cars option.
    static readonly string[,] ImprezaParts={
        {"Data/Cars/subaru impreza04.rcx","0f820e4a6182f39df27fe338946ee66a1d6ad72d9e5fe010a4a1c94b3e029004","ec8d69ac4970f06ef8bc8577de262a822d807cb3a16eb8d82fdaceb0bf72543c"},
        {"Data/Cars/subaru impreza04_arcade.rcx","d341b061ed5cb8261feb7ca1d3e82d4b0e8b48316a00d87ab1971277a731fa4b","7b600141da00466c4c257896f738b9ced067999a3e8dfe266c58bb471640d3fd"},
        {"Data/CarStats/subaru impreza04.cog","bb794861242b8d245e541304f08aa9ac84073f6836c2bbb1e793d76a0a0307bb","a43fdfaca1b1e236fb9bdcd98a736c9cf10068f744a15847589349f6fa551f01"},
        {"Data/Outros/driver_subaru impreza04.rcx","a5965e06b0c0783bdc0706a70390100f7cb93f587f07c7ba67ea2dd1790d53fc","414e59481c9537b925d690aca71b87202f8062d6f3bf5fa5029533eaee57f65c"},
        {"Data/Outros/codriver_subaru impreza04.rcx","7ba9f29bca17234575cfcf529590cfd12c1083e21b78d7584d61430f9d1761a9","1f4f6d25ff9d683943cf103c030205663c5e238e0bce54df7fcad99bdb8a6e20"}
    };
    void EnableImpreza(){
        for(int i=0;i<ImprezaParts.GetLength(0);i++)
            Files.Add(new FileSpec(ImprezaParts[i,0],null,ImprezaParts[i,2]){Impreza=true});
    }
    // The launcher row and its corresponding COG hold the same engine
    // multiplier. 1.20 * (320 / 300) = 1.28. Leave the RPM curve intact.
    static void SetImprezaPower(byte[] data,int offset){
        if(BitConverter.ToSingle(data,offset)!=1.20f)
            throw new InvalidDataException("Unexpected Impreza engine power setting.");
        Buffer.BlockCopy(BitConverter.GetBytes(1.28f),0,data,offset,4);
    }
    static byte[] GenerateImpreza(FileSpec f,string path){
        string original=Path.Combine(Path.GetDirectoryName(path),Path.GetFileName(path).Replace("impreza04","impreza01"));
        int i=0;
        while(i<ImprezaParts.GetLength(0) && ImprezaParts[i,0]!=f.Name)i++;
        if(i==ImprezaParts.GetLength(0) || !File.Exists(original) || Hash(original)!=ImprezaParts[i,1])
            throw new InvalidDataException("The 2004 STI needs the original game file "+Path.GetFileName(original)+". Restore the original car files or uncheck the STI option.");
        var data=File.ReadAllBytes(original);
        if(i==2){
            SetImprezaPower(data,0xc4);
            return data;
        }
        if(i>2)return ImprezaMesh.ConvertOutro(data);
        return ImprezaLivery.PaintArchive(ImprezaMesh.ConvertArchive(data),i==1);
    }
}
