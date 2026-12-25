import sys; sys.argv=['x']; src=open('/tmp/gapall.py').read(); src=src[:src.rindex("if __name__=='__main__':")]
exec(src); import json
import land as _l
R=pickle.load(open('/tmp/rocks.pkl','rb')); C=[r for r in R if len(r)>2 and 3<r[1]<=28 and r[4][2]>=4*r[1] and not r[5]]
used_things=json.load(open('/home/claude/nvfix/fixes/fixes/world/things.json')); print(type(used_things),str(used_things)[:200])
moved=set()
def walk(o):
    if isinstance(o,dict):
        for k,v in o.items():
            try: moved.add(int(k,16) if isinstance(k,str) and len(k)>=6 else int(k))
            except: pass
            walk(v)
    elif isinstance(o,list):
        for v in o: walk(v)
    elif isinstance(o,int) and o>0x1000: moved.add(o)
walk(used_things); print('moved already',len(moved),sum(r[0] in moved for r in C))
# where people walk
NV=collections.defaultdict(list)
for r in db.T['NAVM']:
    d=r.get('DATA'); 
    if not d: continue
    c=r.ref(d); cell=db.W(c); w=cell.par if cell is not None else 0
    if not w or db.W(w) is None or db.W(w).ty!='WRLD': continue
    v=r.get('NVVX'); 
    if not v: continue
    P=np.frombuffer(v[:len(v)//12*12],'<f4').reshape(-1,3); NV[w].append(P)
NV={w:np.concatenate(l) for w,l in NV.items()}; print({db.W(w).ed:len(v) for w,v in NV.items()})
IX={w:collections.defaultdict(list) for w in NV}
for w,P in NV.items():
    for k,(x,y,z) in enumerate(P): IX[w][(int(x//512),int(y//512))].append(k)
out={}; walked=0; still=0; why=collections.Counter()
for r in C:
    i=r[0]
    if i in moved: why['moved']+=1; continue
    v=REFS[i]; w=v[3]; M,ext,P=hang(i); 
    # a walkway over it?
    x0,y0,x1,y1=P[:,0].min(),P[:,1].min(),P[:,0].max(),P[:,1].max(); hit=False
    if w in IX:
        ks=[k for a in range(int(x0//512),int(x1//512)+1) for b in range(int(y0//512),int(y1//512)+1) for k in IX[w].get((a,b),())]
        for k in ks:
            x,y,z=NV[w][k]
            if x0<x<x1 and y0<y<y1:
                g=groundw(w,x,y)
                if g is not None and z-g>22: hit=True; break
    if hit: walked+=1; continue
    V,E=border(basemodel(v[1])[0]); hs=[P[k][2]-groundw(w,P[k][0],P[k][1]) for e in E for k in e if groundw(w,P[k][0],P[k][1]) is not None]
    top=max([h for h in hs if h<=r[1]+14] or [r[1]]); dz=round(min(max(top,r[1])+4,40)*4)/4; out[i]=dz
print(len(out),'to sink; walked on',walked,dict(why)); print('drop',np.percentile(list(out.values()),[5,25,50,75,95,100]))
print('photo',out.get(0x10a18f))
json.dump({'%08x'%k:v for k,v in out.items()},open('/tmp/rocks.json','w'))
# not too deep: no stone of a scattered heap may go away, no rock by more than a fifth of its height
def parts(p,_c={}):
    if p not in _c:
        V,E=border(p); T=[];n=0;VV=[]
        for v,t,al,dbl,eff,name in GEO.get(p):
            if eff or (al&1 and not al&0x200): continue
            VV.append(v);T.append(t+n);n+=len(v)
        T=np.concatenate(T);T=T[(T<n).all(1)]; key=np.round(V*20).astype('i8'); _,idx=np.unique(key,axis=0,return_inverse=True); idx=idx.reshape(-1); par=list(range(idx.max()+1))
        def f(a):
            while par[a]!=a: par[a]=par[par[a]]; a=par[a]
            return a
        for a,b,c in idx[T]: par[f(a)]=f(b); par[f(b)]=f(c)
        g=collections.defaultdict(list)
        for k in np.unique(T): g[f(idx[k])].append(k)
        _c[p]=[V[l] for l in g.values()]
    return _c[p]
fin={}; why=collections.Counter(); R1={r[0]:r for r in R}
for i,dz in out.items():
    v=REFS[i]; p=basemodel(v[1])[0]; w=v[3]
    if 'cliff' in p: why['cliff']+=1; continue
    A=mat(v[4],v[5]).reshape(3,4); hz=R1[i][4][2]
    if dz>26 or dz>.2*hz: why['too deep']+=1; continue
    bad=False
    for Q in parts(p):
        W_=Q@A[:,:3].T+A[:,3]; k=W_[:,2].argmax(); g=groundw(w,W_[k][0],W_[k][1])
        if g is not None and W_[k][2]-g>6 and W_[k][2]-g-dz<.45*(W_[k][2]-g): bad=True; break       # a stone that would lose more than half of what is seen of it
    if bad: why['small stones']+=1; continue
    fin[i]=dz
print(len(fin),dict(why),'photo',fin.get(0x10a18f)); print(collections.Counter(basemodel(REFS[i][1])[0].split('\\')[-1] for i in fin).most_common(12))
json.dump({'%08x'%k:v for k,v in fin.items()},open('/tmp/rocks.json','w'))
