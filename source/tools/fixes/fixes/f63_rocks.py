from fixlib import *
import json,os
group('World')
_J=json.load(open(os.path.join(os.path.dirname(__import__('fixlib').__file__),'fixes','world','rocks.json')))
fix('%d rocks and boulders whose open underside could be seen hanging over the ground sink into it, by 7 to 26 units (a tenth of a person to a third), the big one beside the utility pole in Goodsprings first of all'%len(_J))
for _k,_d in _J.items():
    _i=int(_k,16)
    def _f(r,_d=_d):
        s=S(r); n=nth(s,'DATA',0); v=s[n][1]; z=struct.unpack_from('<f',v,8)[0]; s[n][1]=v[:8]+struct.pack('<f',z-_d)+v[12:]
    each(_i,_f)
