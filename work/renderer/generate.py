"""Generate COM method forwarders from MinGW's public D3D8 interface declarations."""
import argparse
import json
import re
import subprocess
from pathlib import Path
here=Path(__file__).resolve().parent
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--zig', default='zig', help='Path to Zig 0.13.0')
args = parser.parse_args()
env = json.loads(subprocess.check_output([args.zig, 'env']))
if env['version'] != '0.13.0':
    parser.error('Use Zig 0.13.0 to regenerate the Direct3D 8 interface.')
header = (Path(env['lib_dir'])/'libc/include/any-windows-any/d3d8.h').read_text()

def emit(interface,wrap,prefix,custom):
    decl=header.split('DECLARE_INTERFACE_('+interface+',IUnknown)',1)[1].split('};',1)[0]
    methods=re.findall(r'STDMETHOD(_?)\(([^)]+)\)\(THIS_?\s*(.*?)\)\s*PURE;',decl,re.S)
    assert len(methods)==(16 if interface=='IDirect3D8' else 97), len(methods)
    result=[]
    vtable=[]
    for kind,method,args in methods:
        ret,name=map(str.strip,method.split(',')) if kind else ('HRESULT',method.strip())
        func=prefix+'_'+name
        params=[' '.join(p.strip().split()) for p in args.split(',') if p.strip()]
        names=[re.search(r'\w+$',p).group() for p in params]
        signature=','.join([interface+' *self']+params)
        call=','.join(['o->real']+names)
        vtable.append(func)
        if name in custom:
            result.append(f'static {ret} WINAPI {func}({signature});')
        else:
            code=('' if ret=='void' else 'return ')+f'o->real->lpVtbl->{name}({call});'
            result.append(f'static {ret} WINAPI {func}({signature}){{{wrap} *o=({wrap}*)self; {code}}}')
    result.append(f'static {interface}Vtbl {prefix}_methods={{'+',\n'.join(vtable)+'};')
    return '\n'.join(result)
out=emit('IDirect3D8','Api','api',{'AddRef','Release','QueryInterface','CreateDevice'})+'\n'
out+=emit('IDirect3DDevice8','Dev','dev',set('AddRef Release QueryInterface GetDirect3D Reset Present GetBackBuffer SetRenderTarget SetViewport GetViewport DrawPrimitiveUP DrawIndexedPrimitiveUP DrawPrimitive DrawIndexedPrimitive SetTransform SetTextureStageState SetTexture'.split()))
(here/'dispatch.h').write_text(out+'\n')
