"""Handle RCX storage and consistency checks. The texture builder is a separate C# program."""
from pathlib import Path
from hashlib import sha256
from collections import Counter
import sys, json, struct, gzip
from texinfo.rcx import Archive
here=Path(__file__).resolve().parent
original=here/'RallyTest/Data'
stage=here/'Ultrawide/Data'
cache=here/'texture_work'
manifest=cache/'entries.json'
def extract(original=original, groups=("Cars","Levels")):
    incoming=cache/'input'
    incoming.mkdir(exist_ok=True,parents=True)
    (cache/'output').mkdir(exist_ok=True)
    listing={}
    summary=Counter()
    memo={}
    for group in groups:
        for path in sorted((original/group).glob('*.rcx')):
            if path.name.lower()=='carfloor.rcx':continue
            a=Archive(path)
            items=[]
            for e in a.files:
                n=e.name.lower()
                if not n.endswith('.tex') or n.startswith(('shade','gradient','headlights','envmap','metalbump','light_beam','car floor','shadow')):continue
                category='finish' if n=='exterior.tex' else 'overlay' if n in ('mudmap.tex','dustmap.tex') else ('part' if group=='Cars' else 'stage')
                k=(category,sha256(a._data[e.offset:e.offset+e.stored_size]).hexdigest())
                if k not in memo:
                    b=a.read(e)
                    sig,v,w,h,t,m=struct.unpack_from('<6I',b)
                    if (sig,v)!=(0x0DA7ADDE,1) or t not in (21,22,0x31545844,0x33545844,0x35545844):continue
                    if (m<2 and category!='overlay') or min(w,h)<16 or max(w,h)>512 or max(w,h)<64:continue
                    if t==22 and category=='stage':continue
                    key=category+'_'+sha256(b).hexdigest()+'.tex'
                    if not (incoming/key).exists():(incoming/key).write_bytes(b)
                    memo[k]=(key,w,h,t,m)
                key,w,h,t,m=memo[k]
                items.append([e.index,e.name,key,w,h,t,m])
                summary[category]+=1
            if items:listing[path.relative_to(original).as_posix()]=items
        print(group, len(listing),'archives so far;',summary, len(memo),'unique files',flush=True)
    manifest.write_text(json.dumps(listing,indent=1))
def original_archives():
    """Input hashes are part of the checked-in release, independent of drive letters."""
    recipe = gzip.decompress((here/'installer/recipe.tsv.gz').read_bytes())
    return {row[1]:row[2] for line in recipe.decode('ascii').splitlines()
            if (row := line.split('\t'))[0]=='A'}


def rebuild(variant):
    expected=original_archives()
    listing=json.loads(manifest.read_text())
    stats=Counter()
    uniques=set()
    size=0
    largest=[]
    for rel,items in listing.items():
        src=original/rel
        if sha256(src.read_bytes()).hexdigest()!=expected.get('Data/'+rel):
            raise RuntimeError('Source archive differs from the supported release '+rel)
        a=Archive(src)
        changes={}
        for i,name,key,w,h,t,m in items:
            category=key.split('_')[0]
            if category not in variant:continue
            f=cache/'output'/key
            b=f.read_bytes()
            assert struct.unpack_from('<6I',b)==(0x0DA7ADDE,1,w*2,h*2,t,m+(m>1)),(rel,i)
            mult=4 if t in (21,22) else 0.5 if t==0x31545844 else 1
            assert len(b)==int(w*h*4*mult)+(a.entries[i].size if m>1 else 24)
            changes[i]=b
            stats[category]+=1
            uniques.add(key)
        data=a.build(changes)
        dest=stage/rel
        assert stage in dest.resolve().parents
        dest.write_bytes(data)
        assert dest.read_bytes()==data
        size+=len(data)
        largest.append((len(data),rel))
    print('Rebuilt and verified',len(listing),'RCX packs;',len(uniques),'unique upgrades;',stats)
    print('MiB',round(size/1048576),'; largest',sorted(largest,reverse=True)[:3])
if __name__=='__main__':
    if sys.argv[1]=='extract':extract()
    elif sys.argv[1]=='pack':rebuild(set(sys.argv[2:]))
