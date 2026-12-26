"""Bake roadside crowds from the native race and cheering locations.

Run python work/spectators.py --game <stock folder> --mod <mod with Georgia>.
The mod supplies the two Georgian maps and woodland for all 26 courses.
The generated header holds only new spectator positions, facing the approach.
"""
import argparse
from bisect import bisect
from concurrent.futures import ProcessPoolExecutor
from hashlib import sha256
import json
from math import atan2, floor, hypot
from pathlib import Path
from random import Random
from struct import unpack_from

from grass_points import BASE, TRACKS
from texinfo.rcx import Archive
from woods import Land, RECORD, SIZE, distance

COURSES = TRACKS + ["sabaduri1", "turtlelk2"]
OUTPUT = BASE / "renderer/fan_positions.h"


def materials(archive, number):
    # Use the original texture hashes; an HD rebuild changes the keys.
    if number > 24:
        return {"tex03701.tex": "grass", "tex03420.tex": "asphalt",
                "tree_a.tex": "tree", "tree_c.tex": "tree", "tree_d.tex": "tree"}
    classes = json.loads((BASE/"texinfo/materials_plus.json").read_text())
    classes.update(json.loads((BASE/"texinfo/vegetation.json").read_text()))
    return {f.name.lower(): classes.get("stage_"+sha256(archive.read(f)).hexdigest()+".tex")
            for f in archive.files if f.name.lower().endswith(".tex")}


def station(land, x, z):
    """Project a scene event onto the driving spline in metres."""
    nearest = (float("inf"),0)
    for (a,b,u,v,start),end in zip(land.pieces,land.stations):
        t = min(end-start,max(0.,(x-a)*u+(z-b)*v))
        nearest = min(nearest,(hypot(x-a-t*u,z-b-t*v),start+t))
    return nearest


def events(archive, land):
    cfg = archive.read(next(f for f in archive.files if f.name.lower()=="config.cfg"))
    crowds, gates = [], []
    pos = 12
    while pos < len(cfg):
        tag,size = unpack_from("<4sI",cfg,pos)
        pos += 8
        if tag == b"STRT":
            start = station(land,*unpack_from("<f4xf",cfg,pos+308))[1]
        elif tag == b"CHKP":
            for i in range(pos,pos+size,284):
                gates.append(station(land,*unpack_from("<f4xf",cfg,i+260))[1])
        elif tag == b"SNDT":
            for i in range(pos,pos+size,604):
                name = cfg[i+260:i+520].partition(b"\0")[0].lower()
                if b"crowd" in name:
                    d,along = station(land,*unpack_from("<f4xf",cfg,i+568))
                    if d < 65:
                        crowds.append((along,b"large" in name))
        pos += size
    # RCX stores controls out of sequence on Manx 2 and several other stages.
    gates.sort(key=lambda s: abs(s-start))
    return start,gates[-1],crowds,gates[1:-1]


def cell(x,z):
    return floor(x/SIZE),floor(z/SIZE)


def reserve(land, path):
    raw = path.read_bytes()
    if len(raw) != 4+unpack_from("<I",raw)[0]*RECORD.size:
        raise ValueError(f"Bad scenery: {path}")
    for x,y,z,width,height,angle,tint,kind in RECORD.iter_unpack(raw[4:]):
        radius = max(.9,width*.2) if kind<6 else width*.5
        land.occupied[cell(x,z)].append((x,z,radius))


def group(land, along, side, rng, count, depth, forward):
    """A loose single or staggered double row parallel to the verge."""
    a,b,u,v,start = land.pieces[bisect(land.stations,along)]
    a += u*(along-start)
    b += v*(along-start)
    row = min(count, max((count+1)//2, rng.randint(5,8)))
    spots = []
    for i in range(count):
        across = side*(depth + rng.uniform(-.24,.24) + (i//row)*1.12)
        shift = (i%row-(row-1)/2)*1.13 + rng.uniform(-.13,.13) + (i//row)*.42
        x,z = a+u*shift-v*across,b+v*shift+u*across
        c = cell(x,z)
        if any(distance(x,z,line)<6.2 for line in land.lines.get(c,())):
            continue
        face = land.locate(c,x,z)
        if not face or face[3]>.33 or face[4] == "rock":
            continue
        if not land.separated(c,x,z,.45) or not land.clear(c,x,z,.4):
            continue
        if any(hypot(x-p,z-q)<.87 for p,_,q,_ in spots):
            continue
        lead = forward*rng.uniform(1.5,5)
        yaw = atan2(v*across-u*lead,-u*across-v*lead)
        spots.append((x,face[0],z,yaw))
    return spots


def generate(job):
    n,game,mod = job
    name = COURSES[n-1]
    path = (game if n<=24 else mod)/"Data/Levels"/(name+".rcx")
    archive = Archive(path)
    land = Land(path,n,names=materials(archive,n))
    reserve(land,mod/"Data/RCX-Grass"/f"{n:02d}.woods")
    start,finish,crowds,gates = events(archive,land)
    # A few stock splines (e.g. Kenya 1) run against the race direction.
    forward = 1 if start < finish else -1
    start,finish = sorted((start,finish))
    if not 0 <= start < finish <= land.length:
        raise ValueError(f"Bad course bounds for {name}: {start}, {finish}")
    rng = Random(0xFA0000+n)
    result = []
    used = []

    def add(at, count, side=0, reach=28):
        best = []
        for trial in range(48):
            radius = reach * (trial+1)/48
            s = at + rng.uniform(-radius,radius)
            sign = side or rng.choice((-1,1))
            if s<start+3 or s>finish-3:
                continue
            if any(k==sign and abs(s-prev)<21 for prev,k in used):
                continue
            # The snowbanks and broad USA verges can extend past 12 m.
            if n<=4 or 17<=n<=20:
                depth = rng.uniform(12.4,19.5) if trial%3 else rng.uniform(7,12.4)
            else:
                depth = rng.uniform(10.4,16.4) if trial%4==3 else rng.uniform(6.6,10.4)
            people = group(land,s,sign,rng,count,depth,forward)
            if len(people)>len(best):
                best,location = people,(s,sign)
                if len(best) >= count-1:
                    break
        if len(best)>=3:
            result.extend(best)
            used.append(location)
            for x,y,z,_ in best:
                land.occupied[cell(x,z)].append((x,z,.5))

    # Concentrate fans at gates and beside existing crowd audio. Fill gaps
    # on quiet events with small parties near timing controls and viewpoints.
    for sign in (-1,1):
        add(start+19,12,sign,24)
        add(finish-18,11,sign,24)
    gates_count = len(result)
    rng.shuffle(crowds)
    for along,large in crowds:
        if len(result)>=120:
            break
        add(along,10 if large else 7)
    crowd_count = len(result)-gates_count
    rng.shuffle(gates)
    for at in gates:
        if len(result)>=112:
            break
        add(at,9)
    for _ in range(48):
        if len(result)>=105:
            break
        add(rng.uniform(start,finish),7)
    if not 50<=len(result)<=150:
        raise ValueError(f"Unexpected crowd size in {name}: {len(result)}")
    print(f"{name}: {len(result)} in {len(used)} groups; gates {gates_count}, cheering {crowd_count}",flush=True)
    return result


def build(game, mod, destination):
    jobs = [(i,game,mod) for i in range(1,len(COURSES)+1)]
    lines = ["// Generated by work/spectators.py. RCX X,Y,Z (metres), yaw (radians).",
             "static const FanSpot fanSpots[]={"]
    offsets = [0]
    with ProcessPoolExecutor(max_workers=4) as pool:
        for name,spots in zip(COURSES,pool.map(generate,jobs)):
            lines.append("    // "+name)
            for x,y,z,yaw in spots:
                lines.append(f"    {{{x:.3f}f,{y:.3f}f,{z:.3f}f,{yaw:.5f}f}},")
            offsets.append(offsets[-1]+len(spots))
    lines += ["};","static const unsigned fanOffsets[27]={"+",".join(map(str,offsets))+"};"]
    destination.write_text("\n".join(lines)+"\n",encoding="ascii")
    print(f"{offsets[-1]} spectators in {destination}")


if __name__=="__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--game", type=Path, required=True)
    parser.add_argument("--mod", type=Path, required=True)
    parser.add_argument("--output", type=Path, default=OUTPUT)
    args = parser.parse_args()
    build(args.game,args.mod,args.output)
