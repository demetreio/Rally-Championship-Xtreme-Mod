"""Build per-entry road patches for the current stage packs.

Run after the vegetation and distance passes. Read the actual driving line,
road surface IDs and blended texture coordinates to measure texture density.
Keep the game archives untouched. All generated files go in leaves_scratch.
"""
from collections import defaultdict
from concurrent.futures import ProcessPoolExecutor
from hashlib import sha256
import json
import os
from math import ceil, floor, hypot, sqrt
from pathlib import Path
from struct import unpack_from
import subprocess

from texinfo.stage_mesh import StageMesh
from texinfo.rcx import Archive

BASE = Path(__file__).resolve().parent
LEVELS = BASE/'distance_scratch/Levels'
OUT = BASE/'leaves_scratch/roads'


def catalogue():
    kinds = json.loads((BASE/'texinfo/materials_plus.json').read_text())
    names = [row.split('\t')[1] for row in (BASE/'texinfo/review.tsv').read_text(encoding='utf8').splitlines()]
    if sha256(''.join(names).encode()).hexdigest() != '1c35bd972b54cbb6474ba91bc271e4a48a8ca896bdecfde5240beb3fe8cc373f':
        raise ValueError('Unrecognized texture set')
    # Manx uses a nearly featureless dark road tile missing from the terrain
    # classification. Keep woodland litter and mixed grass shoulders separate.
    kinds[names[948]] = 'asphalt'
    kinds[names[492]] = kinds[names[578]] = 'excluded'
    for i in [1259,1262,*range(1766,1770)]:
        kinds[names[i]] = 'snow'
    entries = json.loads((BASE/'texture_work/entries.json').read_text())
    return {Path(rel).stem.lower(): {name.lower():(idx,key,kinds[key],w,h)
            for idx,name,key,w,h,fmt,mips in rows
            if fmt in (0x31545844,0x33545844) and mips>=3
            and kinds.get(key) in ('asphalt','gravel','dirt','snow','ice')
            and ('snow'!=kinds[key] or name.lower().startswith('arc_road'))
            and 'grass' not in name.lower()}
            for rel,rows in entries.items() if rel.startswith('Levels/')}


def measure(path):
    mesh = StageMesh(path)
    textures = catalogue()[path.stem.lower()]
    probes = defaultdict(list)
    # Probe the line and both tyre lanes every two metres. Each probe carries
    # a third of its segment's length, divided by the number of subdivisions.
    for (x,z),(u,v) in zip(mesh.driving_line,mesh.driving_line[1:]):
        length = hypot(u-x,v-z)
        count = ceil(length/2)
        for i in range(count):
            for lateral in (-1.6,0.,1.6):
                px = x+(u-x)*(i+.5)/count+(z-v)*lateral/length
                pz = z+(v-z)*(i+.5)/count+(u-x)*lateral/length
                probes[floor(px/6),floor(pz/6)].append((px,pz,length/(3*count)))
    usage = defaultdict(float)
    density = defaultdict(float)
    for primary,secondary,_,surface,vs,ids in mesh.groups(textures):
        if surface not in (2,3,5,7,10,16,17):
            continue
        for i in range(2,len(ids)):
            a,b,c = vs[ids[i-2]],vs[ids[i-1]],vs[ids[i]]
            if i&1:
                a,b=b,a
            bx,by,bz=b[0]-a[0],b[1]-a[1],b[2]-a[2]
            cx,cy,cz=c[0]-a[0],c[1]-a[1],c[2]-a[2]
            area=bx*cz-cx*bz
            if area<=.001 or hypot(by*cz-cy*bz,bx*cy-cx*by)>.65*area:
                continue
            support=blend=0.
            for ix in range(floor(min(a[0],b[0],c[0])/6),floor(max(a[0],b[0],c[0])/6)+1):
                for iz in range(floor(min(a[2],b[2],c[2])/6),floor(max(a[2],b[2],c[2])/6)+1):
                    for x,z,d in probes.get((ix,iz),()):
                        r=((x-a[0])*cz-(z-a[2])*cx)/area
                        t=(bx*(z-a[2])-bz*(x-a[0]))/area
                        if r<0 or t<0 or r+t>1:
                            continue
                        support+=d
                        if secondary:
                            blend+=d*((1-r-t)*(a[3]>>24)+r*(b[3]>>24)+t*(c[3]>>24))/255.
            for name,metres,k in ((primary,support-blend,4),(secondary,blend,6)):
                if name not in textures or metres<.001:
                    continue
                _,key,_,w,h=textures[name]
                uv_area=abs((b[k]-a[k])*(c[k+1]-a[k+1])-(c[k]-a[k])*(b[k+1]-a[k+1]))
                usage[key]+=metres
                density[key]+=metres*4*w*h*uv_area/area
    return {key:(round(m),round(sqrt(density[key]/m),1)) for key,m in usage.items() if m>=25}


def run():
    for subdir in ('source','processed','patches'):
        (OUT/subdir).mkdir(exist_ok=True,parents=True)
    stages = sorted(LEVELS.glob('*.rcx'))
    tracks = [p for p in stages if not p.stem.lower().endswith('_arcade')]
    with ProcessPoolExecutor(max_workers=5) as pool:
        measurements=dict(zip((p.stem.lower() for p in tracks),pool.map(measure,tracks)))
    (OUT/'coverage.json').write_text(json.dumps(measurements,indent=2))
    data=catalogue()
    jobs={}
    patches=[]
    # Give the longest two stretches a separate aggregate pass. Additional
    # close-range texture levels are prepared in RoadSurface.CloseSurface.
    for path in stages:
        stage=path.stem.lower()
        usage=measurements[stage.removesuffix('_arcade')]
        primary=sorted(usage,key=lambda key:usage[key][0],reverse=True)[:2]
        archive=Archive(path)
        for idx,key,material,w,h in data[stage].values():
            if key not in usage:
                continue
            metres,ppm=usage[key]
            entry=archive.entries[idx]
            raw=archive.read(entry)
            header=unpack_from('<6I',raw)
            if header[:4]!=(0x0da7adde,1,2*w,2*h) or header[4] not in (0x31545844,0x33545844):
                raise ValueError(f'Unexpected surface {path.name} {idx}')
            high=key in primary and metres>=550 and max(w,h)<=128
            name=key[:-4]+('_hd.tex' if high else '.tex')
            src=OUT/'source'/name
            if name in jobs:
                if src.read_bytes()!=raw:
                    raise ValueError(f'Diverging material {name}')
            else:
                src.write_bytes(raw)
            if name not in jobs or jobs[name]['metres']<metres:
                jobs[name]=dict(kind=material,metres=metres,scale=ppm,large=high)
            patches.append((path.stem,idx,name))
    (OUT/'jobs.json').write_text(json.dumps(jobs,indent=2))
    program=OUT/'RoadSurface.exe'
    subprocess.run([Path(os.environ['WINDIR'])/'Microsoft.NET/Framework64/v4.0.30319/csc.exe',
                    '/nologo','/optimize+','/r:System.Web.Extensions.dll','/r:System.Drawing.dll',f'/out:{program}',
                    BASE/'codec/DxtCodec.cs',BASE/'codec/RoadSurface.cs'],check=True)
    subprocess.run([program,OUT,BASE/'woodland/ground.png'],check=True)
    growth=defaultdict(int)
    for stem,idx,name in patches:
        dest=OUT/'patches'/stem/f'{idx}.tex'
        dest.parent.mkdir(parents=True,exist_ok=True)
        payload=(OUT/'processed'/name).read_bytes()
        growth[stem]+=len(payload)-(OUT/'source'/name).stat().st_size
        dest.write_bytes(payload)
        if payload!=dest.read_bytes():
            raise IOError(dest)
    print(f'{len(jobs)} materials in {len(patches)} entries across {len(growth)} packs. '
          f'Added {sum(growth.values())/1048576:.2f} MiB in total, {max(growth.values())/1048576:.2f} MiB maximum per stage.')


if __name__=='__main__':
    run()
