"""Read back the generated spectator header against all 39 race maps."""
import argparse
from concurrent.futures import ProcessPoolExecutor
from math import hypot, sin, cos, isfinite
from pathlib import Path
import re

from spectators import COURSES, OUTPUT, cell, materials, reserve
from texinfo.rcx import Archive
from woods import Land, distance


def check(job):
    n,path,mod,spots = job
    land = Land(path,n,names=materials(Archive(path),n))
    reserve(land,mod/"Data/RCX-Grass"/f"{n:02d}.woods")
    errors = []
    for x,y,z,yaw in spots:
        c = cell(x,z)
        face = land.locate(c,x,z)
        issue = None
        lines = land.lines.get(c,())
        if not face or abs(y-face[0])>.01 or face[3]>.34:
            issue = "ground"
        elif not land.clear(c,x,z,.39):
            issue = "hazard"
        elif not land.separated(c,x,z,.44):
            issue = "prop"
        elif min(distance(x,z,line) for line in lines)<6.19:
            issue = "road"
        elif min(distance(x+6*sin(yaw),z+6*cos(yaw),line) for line in lines) >= min(distance(x,z,line) for line in lines):
            issue = "facing"
        elif min(hypot(x-a,z-b) for a,_,b,_ in spots if (a,b)!=(x,z))<.85:
            issue = "spacing"
        if issue:
            errors.append((issue,x,y,z))
    if errors:
        print(path.name,len(errors),errors[:4],flush=True)
    return len(errors)


def run(game,mod):
    text = OUTPUT.read_text()
    spots = [tuple(float(s) for s in row.split("f,")) for row in re.findall(r"\{([-0-9.,f]+)f\},",text)]
    offsets = [int(s) for s in text.split("fanOffsets[27]={")[1].split("}")[0].split(",")]
    if len(offsets)!=27 or offsets[0]!=0 or offsets[-1]!=len(spots):
        raise ValueError("Invalid spectator table")
    jobs = []
    for n,name in enumerate(COURSES,1):
        group = spots[offsets[n-1]:offsets[n]]
        if not 50<=len(group)<=150 or len(set(group))!=len(group) or not all(isfinite(v) for row in group for v in row):
            raise ValueError(name)
        path = (game if n<=24 else mod)/"Data/Levels"/(name+".rcx")
        jobs.append((n,path,mod,group))
        arcade = path.with_stem(name+"_arcade")
        if arcade.is_file():
            jobs.append((n,arcade,mod,group))
    with ProcessPoolExecutor(max_workers=4) as pool:
        count = sum(pool.map(check,jobs))
    if count:
        raise ValueError(f"{count} unsafe spectator placements")
    print(f"{len(spots)} spectators checked on {len(jobs)} maps.")


if __name__=="__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--game", type=Path, required=True)
    parser.add_argument("--mod", type=Path, required=True)
    args = parser.parse_args()
    run(args.game,args.mod)
