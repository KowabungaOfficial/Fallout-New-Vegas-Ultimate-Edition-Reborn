import sys; sys.path.insert(0,'.')
import db,struct,numpy as np
L={}
for r in db.T['LAND']: L[r.par if isinstance(r.par,int) else r.par]=r
best=[]
def H(v):
    off,=struct.unpack_from('<f',v); d=np.frombuffer(v[4:4+1089],np.int8).reshape(33,33).astype(float); d[:,0]=np.cumsum(d[:,0]); d=np.cumsum(d,1); return (d+off)*8
print(list(L)[:2], db.T['CELL'][0].par)
for c in db.T['CELL']:
    if c.f or not c.get('XCLC') or not c.get('XCLW') or c.id not in L: continue
    w=struct.unpack('<f',c.get('XCLW'))[0]
    if abs(w)>1e6: continue
    g=L[c.id].get('VHGT'); 
    if not g: continue
    h=H(g); dep=w-h; 
    if (dep>300).mean()>.8: best.append(((dep).min(),dep.mean(),struct.unpack('<ii',c.get('XCLC')[:8]),w,db.W(c.par).ed if db.W(c.par) else c.par,c.ed))
best.sort(reverse=True,key=lambda b:b[0]); print(len(best)); print(best[:12])
