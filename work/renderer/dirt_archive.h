// Read only the alpha of the player's vehicle-specific mud coverage map.
// Arcade packs omit the map, so both versions use the corresponding rally
// file. Stock maps have a headerless RefPack stream. HD maps are stored raw.
enum { DIRT_RES=256, DIRT_PIXELS=DIRT_RES*DIRT_RES };

static BOOL dirtUnpack(const BYTE *src,UINT size,BYTE *dst,UINT expected){
    UINT i=0,o=0;
    while(i<size){
        UINT code=src[i++],copy,run=0,back=0;
        if(code>=252){
            copy=code&3;
            if(size-i!=copy || expected-o!=copy)return FALSE;
            memcpy(dst+o,src+i,copy);
            return TRUE;
        }
        if(code<128){
            if(size-i<1)return FALSE;
            copy=code&3;
            run=((code&28)>>2)+3;
            back=((code&96)<<3)+src[i]+1;
            ++i;
        }else if(code<192){
            if(size-i<2)return FALSE;
            copy=src[i]>>6;
            run=(code&63)+4;
            back=((src[i]&63)<<8)+src[i+1]+1;
            i+=2;
        }else if(code<224){
            if(size-i<3)return FALSE;
            copy=code&3;
            run=((code&12)<<6)+src[i+2]+5;
            back=((code&16)<<12)+(src[i]<<8)+src[i+1]+1;
            i+=3;
        }else copy=(code-223)*4;
        if(copy>size-i || copy+run>expected-o)return FALSE;
        memcpy(dst+o,src+i,copy);
        i+=copy;o+=copy;
        if(back>o)return FALSE;
        for(UINT n=0;n<run;n++,o++)dst[o]=dst[o-back];
    }
    return FALSE;
}

static BOOL dirtMap(FILE *file,BYTE *mask){
    DWORD header[3];
    if(fread(header,sizeof(header),1,file)!=1 || header[0]!=0xb00b5ec6 ||
       (header[1]!=1 && header[1]!=4) || header[2]>2048)return FALSE;
    for(DWORD i=0;i<header[2];i++){
        struct {char name[256];DWORD parent,kind,decoded,stored,offset,index,reserved[4];} entry;
        if(fread(&entry,sizeof(entry),1,file)!=1 || entry.index!=i)return FALSE;
        entry.name[255]=0;
        if(entry.kind!=6 || _stricmp(entry.name,"mudmap.tex"))continue;
        UINT bytes=entry.decoded?entry.decoded:entry.stored;
        if((bytes!=24+512*512*4 && bytes!=24+1024*1024*4) || !entry.stored ||
           entry.stored>bytes*2 || entry.offset>0x7fffffffu || fseek(file,entry.offset,SEEK_SET))
            return FALSE;
        DWORD *data=malloc(bytes);
        if(!data)return FALSE;
        BOOL ok;
        if(entry.decoded){
            BYTE *packed=malloc(entry.stored);
            ok=packed && fread(packed,1,entry.stored,file)==entry.stored &&
               dirtUnpack(packed,entry.stored,(BYTE*)data,bytes);
            free(packed);
        }else ok=fread(data,1,bytes,file)==bytes;
        UINT n=bytes==24+512*512*4?512:1024;
        ok=ok && data[0]==0xda7adde && data[1]==1 && data[2]==n && data[3]==n &&
           data[4]==D3DFMT_A8R8G8B8 && data[5]==1;
        if(ok){
            UINT stride=n/DIRT_RES;
            for(UINT y=0;y<DIRT_RES;y++)for(UINT x=0;x<DIRT_RES;x++){
                const DWORD *p=data+6+(y*n+x)*stride;
                UINT sum=0;
                for(UINT j=0;j<stride;j++)for(UINT k=0;k<stride;k++)sum+=p[j*n+k]>>24;
                mask[y*DIRT_RES+x]=(BYTE)(sum/(stride*stride));
            }
        }
        free(data);
        return ok;
    }
    return FALSE;
}

static BOOL dirtCoverage(const char *car,BYTE *mask){
    char path[128];
    // Car names come exclusively from the built-in fingerprint table.
    snprintf(path,sizeof(path),"Cars\\%s",car);
    FILE *f=fopen(path,"rb");
    if(!f)return FALSE;
    BOOL ok=dirtMap(f,mask);
    fclose(f);
    return ok;
}
