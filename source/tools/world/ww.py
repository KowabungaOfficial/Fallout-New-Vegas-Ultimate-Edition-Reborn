exec(open('/tmp/deep.py').read().split('best.sort')[0].replace('print(list','#print(list'))
import collections
S=collections.defaultdict(list)
for c in db.T['CELL']:
    if c.id not in L or not c.get('XCLC'): continue
    g=L[c.id].get('VHGT'); w=db.W(c.par)
    if not g or not w: continue
    h=H(g); xy=struct.unpack('<ii',c.get('XCLC')[:8]); wh=struct.unpack('<f',c.get('XCLW'))[0] if c.get('XCLW') else None
    S[w.ed].append((h.min(),h.max(),xy,wh,c.get('DATA')[0]&2))
for r in db.T['WRLD']:
    s=S.get(r.ed)
    if not s: print(r.ed,'no land cells'); continue
    d=struct.unpack('<ff',r.get('DNAM')); f=r.get('DATA')[0]
    low=[x for x in s if x[0]<d[1]]
    wat=[x for x in s if x[3] is not None and abs(x[3])<1e6 and x[4]]
    near=[x for x in low if max(abs(x[2][0]),abs(x[2][1]))<=6]
    print(r.ed,'flags',hex(f),'land,water',d,'cells',len(s),'below water',len(low),'near',len(near),'min',min(x[0] for x in s),'cells with water',len(wat),sorted({x[3] for x in wat})[:5])
