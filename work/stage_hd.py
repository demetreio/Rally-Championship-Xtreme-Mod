import json
from pathlib import Path
import struct
from hashlib import sha256
from texinfo.rcx import Archive
w=Path(__file__).resolve().parent
src=w/'Ultrawide'
dst=w/'RallyHD'
assert dst.resolve().parent==w
terrain=w/'terrain_work'
keys=json.loads((w/'texinfo/materials_plus.json').read_text())
packs=json.loads((w/'texture_work/entries.json').read_text())
n=f=0
for rel,items in packs.items():
    if not rel.startswith('Levels/'): continue
    a=Archive(src/'Data'/rel)
    changes={}
    for i,name,key,width,h,fmt,mips in items:
        if key not in keys:continue
        raw=(terrain/key).read_bytes()
        assert a.entries[i].name==name and len(raw)==a.entries[i].size
        assert struct.unpack_from('<6I',raw)==(0x0da7adde,1,width*2,h*2,fmt,mips+1)
        changes[i]=raw
    data=a.build(changes)
    target=dst/'Data'/rel
    target.write_bytes(data)
    assert target.read_bytes()==data
    n+=len(changes);f+=1
print(n,'upgraded material entries across',f,'stage files')
base=(src/'Rally.exe').read_bytes()
assert sha256(base).hexdigest()=='1dd3c32251fc50d1d33d0f0b2169531c3f1d3530f316400d0cd18f3b7af9f5f1'
assert base.count(b'd3d8.dll\0')==base.count(b'Direct3DCreate8\0')==1
module=(w/'renderer/rcx8.dll').read_bytes()
assert b'CreateRally8@4\0' in module
for name,asp in [('Rally.exe',3440/1440),('Rally4K.exe',3840/2160)]:
    exe=bytearray(base)
    struct.pack_into('<f',exe,0xa12b0,asp)
    exe=exe.replace(b'd3d8.dll\0',b'rcx8.dll\0').replace(b'Direct3DCreate8\0',b'CreateRally8@4\0\0')
    assert len(exe)==len(base)
    (dst/name).write_bytes(exe)
    print(name,len(exe),sha256(exe).hexdigest())
(dst/'rcx8.dll').write_bytes(module)
(dst/'RCX-Trace.txt').touch()
