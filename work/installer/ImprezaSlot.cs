using System;
using System.IO;
using System.Text;

// All addresses refer to one of the two launchers already identified by
// SetDisplay. Only the data tables grow. The compact view reuses its existing instructions.
internal sealed partial class Assets {
    const int StockCars=28, Subaru01=26, CarStride=696;
    static void CheckCar(bool ok){
        if(!ok)throw new InvalidDataException("This launcher has an unsupported car table.");
    }
    static void CarPointer(byte[] b,int at,int from,int to){
        CheckCar(BitConverter.ToInt32(b,at)==from);
        Put(b,at,BitConverter.GetBytes(to));
    }
    static void CarCount(byte[] b,int at,int expected){
        CheckCar(b[at]==expected);
        b[at]++;
    }

    // Each lookup has its own bounds and one or more users. Keep the 2001
    // entry intact and append a separate value for car 28 in each table.
    static void CarLookup(byte[] b,int raw,int address,int previous,int[] users){
        Buffer.BlockCopy(b,previous-0x400000,b,raw,StockCars*4);
        int value=BitConverter.ToInt32(b,previous-0x400000+Subaru01*4);
        Put(b,raw+4*StockCars,BitConverter.GetBytes(value));
        foreach(int at in users)CarPointer(b,at,previous,address);
    }

    static void CarPath(byte[] b,int at,string oldName,string newName){
        CheckCar(newName.Length<=oldName.Length &&
            Encoding.ASCII.GetString(b,at,oldName.Length+1)==oldName+"\0");
        Array.Clear(b,at,oldName.Length);
        Put(b,at,Encoding.ASCII.GetBytes(newName));
    }

    internal static byte[] PatchImpreza(byte[] original){
        bool cd=original.Length==770048;
        int pe=BitConverter.ToInt32(original,60), opt=pe+24;
        int sections=BitConverter.ToUInt16(original,pe+6);
        int header=opt+224+40*sections;
        int rva=BitConverter.ToInt32(original,opt+56);
        int raw=original.Length, address=0x400000+rva;
        const int length=0x6000;
        CheckCar((cd || raw==851968) && sections==(cd?4:5) &&
                 BitConverter.ToUInt16(original,pe+20)==224 &&
                 BitConverter.ToInt32(original,opt+28)==0x400000 &&
                 BitConverter.ToInt32(original,opt+32)==4096 &&
                 BitConverter.ToInt32(original,opt+36)==4096 &&
                 rva==(cd?0x2a5000:0x2c0000) && header+40<=4096);
        for(int n=0;n<40;n++)CheckCar(original[header+n]==0);
        var b=new byte[raw+length];
        Buffer.BlockCopy(original,0,b,0,raw);
        Put(b,header,Encoding.ASCII.GetBytes(".rcxcar\0"));
        Put(b,header+8,BitConverter.GetBytes(length));
        Put(b,header+12,BitConverter.GetBytes(rva));
        Put(b,header+16,BitConverter.GetBytes(length));
        Put(b,header+20,BitConverter.GetBytes(raw));
        Put(b,header+36,BitConverter.GetBytes(0xc0000040u)); // initialized, writable, non-executable
        Put(b,pe+6,BitConverter.GetBytes((ushort)(sections+1)));
        Put(b,opt+8,BitConverter.GetBytes(BitConverter.ToInt32(b,opt+8)+length));
        Put(b,opt+56,BitConverter.GetBytes(rva+length));

        int stock=cd?0xaa0a0:0xbaa00, accessor=cd?0x76bb2:0x776b2;
        for(int id=0;id<StockCars;id++)CheckCar(BitConverter.ToInt32(b,stock+id*CarStride)==id);
        int donor=stock+Subaru01*CarStride, slot=raw+StockCars*CarStride;
        CheckCar(Encoding.ASCII.GetString(b,BitConverter.ToInt32(b,donor+16)-0x400000,17)=="subaru impreza01\0");
        Buffer.BlockCopy(b,stock,b,raw,StockCars*CarStride);
        Buffer.BlockCopy(b,donor,b,slot,CarStride);
        Put(b,slot,BitConverter.GetBytes(StockCars));
        Put(b,slot+8,BitConverter.GetBytes(address+0x4f00));
        Put(b,slot+16,BitConverter.GetBytes(address+0x4f20));
        Put(b,raw+0x4f00,Encoding.ASCII.GetBytes("Impreza STI '04\0"));
        Put(b,raw+0x4f20,Encoding.ASCII.GetBytes("subaru impreza04\0"));
        SetImprezaPower(b,slot+0x28);
        // A slightly closer six-speed set for the '04. Keep the Subaru
        // AWD balance, final drive and top gear from the original.
        float[] gears={2.84f,2.105f,1.675f,1.355f,1.105f};
        for(int k=0;k<gears.Length;k++)Put(b,slot+0x12c+4*k,BitConverter.GetBytes(gears[k]));
        CarPointer(b,accessor,0x400000+stock,address);
        CarPointer(b,accessor+16,0x400000+stock,address);
        CarPointer(b,accessor+35,0x400000+stock+StockCars*CarStride,address+(StockCars+1)*CarStride);

        // Loader, group lookup, group count, forward/reverse cycling and
        // file discovery. Do not alter the original unlock lists or saves.
        foreach(int at in cd
            ? new[]{0x1fe5d,0x3527b,0x352a7,0x352c2,0x352dd,0x352ec,0x35308,0x35313,0x3533b,0x4776e}
            : new[]{0x221f3,0x36b5b,0x36b87,0x36ba2,0x36bbd,0x36bcc,0x36be8,0x36bf3,0x36c1b,0x489ce})
            CarCount(b,at,StockCars);
        CarCount(b,cd?0x1fe8e:0x22224,StockCars-1);

        int text=cd?0x49e300:0x4af22c;
        CarLookup(b,raw+0x5000,address+0x5000,text,cd
            ? new[]{0x33dce,0x34259,0x342c2,0x3432c,0x34398,0x343d3,0x347b3,0x3481a,0x34882,0x348ec,0x34925}
            : new[]{0x355d3,0x35a7e,0x35ae7,0x35b51,0x35bbd,0x35bf8,0x35ff8,0x3605f,0x360c7,0x36131,0x3616a});
        // The compact menu did description[car + line], which let the
        // 2001 car read rows belonging to its neighbors. As in the full
        // view, first load description[car] into ECX, then add the line.
        int compact=cd?0x33dc9:0x355ce;
        CheckCar(b[compact]==0x03 && b[compact+1]==(cd?0xc6:0xc7) &&
                 b[compact+2]==0x8b && b[compact+3]==0x0c && b[compact+4]==0x85);
        Buffer.BlockCopy(b,compact+2,b,compact,7);
        b[compact+7]=0x03;
        b[compact+8]=(byte)(cd?0xce:0xcf); // add ecx,esi (CD) or ecx,edi

        CarLookup(b,raw+0x5100,address+0x5100,text+112,cd
            ? new[]{0x33ea1,0x34415,0x34a69,0x39712} : new[]{0x356ac,0x35c3a,0x3629f,0x3b0a2});
        CarLookup(b,raw+0x5200,address+0x5200,text+224,cd
            ? new[]{0x33f1f,0x34bca} : new[]{0x35752,0x3641f});
        CarLookup(b,raw+0x5300,address+0x5300,cd?0x49efd8:0x4aff04,new[]{cd?0x33ace:0x352ee});
        CarLookup(b,raw+0x5400,address+0x5400,cd?0x4a4260:0x4b4ae0,cd
            ? new[]{0x50abc,0x50ac3} : new[]{0x5178c,0x51793});

        // Room for the extra timing icon. Some end pointers are also
        // starts of unrelated arrays, so redirect only the matching users.
        int hud=cd?0x60bd88:0x625c60, icons=address+0x5500;
        foreach(int at in cd ? new[]{0x5ea8a,0x5ecbc,0x6051c,0x60575}
                             : new[]{0x5f8b6,0x5fb57,0x61393,0x613ea})
            CarPointer(b,at,hud,icons);
        if(cd)CarCount(b,0x5ea91,StockCars);
        else CarPointer(b,0x5f8e5,hud+112,icons+116);
        CarPointer(b,cd?0x5ecd6:0x5fb6d,hud+112,icons+116);
        // Original launchers cannot resolve saved ID 28. Use copies for
        // every save format that can refer to the extended roster.
        CarPath(b,cd?0xa3d70:0xb4568,"GlobalData.dat","Global04.dat");
        CarPath(b,cd?0x9fa0c:0xb093c,"SavedGames","Saved04");
        CarPath(b,cd?0x9fa5c:0xb0984,"Profiles","Garage04");
        CarPath(b,cd?0xa1804:0xb1f78,"Replays","Clips04");
        CarPath(b,cd?0x9e168:0xaf09c,"replays/track_%d.rec","Clips04/track_%d.rec");
        CarPath(b,cd?0x99c28:0xaab68,"replays/rtrack_%d.rec","Clips04/rtrack_%d.rec");
        CarPath(b,cd?0xa4014:0xb4898,"RallyRecords.dat","Rally04.dat");
        CarPath(b,cd?0xa4028:0xb48ac,"TrackRecords.dat","Track04.dat");
        CarPath(b,cd?0xa403c:0xb48c0,"TrackTimes.dat","Times04.dat");
        return b;
    }
}
