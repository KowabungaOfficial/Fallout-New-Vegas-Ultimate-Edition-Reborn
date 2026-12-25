import sys,os; sys.path.insert(0,'/home/claude/nvfix/world'); sys.path.insert(0,'/home/claude/nvfix/fixes'); os.chdir('/home/claude/nvfix/world')
from scene import *
import scene,land; scene.CONV=0
WV=0xda726; C0=(-71500,1500); RAD=9000
def ground(x,y):
    cx,cy=int(math.floor(x/4096)),int(math.floor(y/4096)); h=land.H.get((WV,cx,cy))
    if h is None: return None
    fx=(x-cx*4096)/128; fy=(y-cy*4096)/128; i=min(31,int(fx)); j=min(31,int(fy)); u=fx-i; v=fy-j
    a,b,c,d=h[j][i],h[j][i+1],h[j+1][i],h[j+1][i+1]
    if (i+j)&1==0: return a+(b-a)*u+(d-b)*v if u>=v else a+(d-c)*u+(c-a)*v
    return a+(b-a)*u+(c-a)*v if u+v<=1 else d+(c-d)*(1-u)+(b-d)*(1-v)
_bd={}
def border(p):
    if p in _bd: return _bd[p]
    V=[];T=[];n=0
    for v,t,al,dbl,eff,name in GEO.get(p) or []:
        if eff or (al&1 and not al&0x200): continue
        V.append(v);T.append(t+n);n+=len(v)
    if not V: _bd[p]=None; return None
    V=np.concatenate(V);T=np.concatenate(T); T=T[(T<n).all(1)]
    key=np.round(V*20).astype('i8'); _,idx=np.unique(key,axis=0,return_inverse=True); idx=idx.reshape(-1); W=idx[T]
    cnt=collections.Counter()
    for t in W:
        for a,b in ((0,1),(1,2),(2,0)):
            if t[a]!=t[b]: cnt[(min(t[a],t[b]),max(t[a],t[b]))]+=1
    first={}
    for k,i in enumerate(idx): first.setdefault(i,k)
    E=[(first[a],first[b]) for (a,b),c in cnt.items() if c==1]
    _bd[p]=(V,E); return _bd[p]
if __name__=='__main__':
    out=[]
    for i,v in REFS.items():
        if v[0]!='REFR' or v[3]!=WV or v[6]&0x820: continue
        if math.hypot(v[4][0]-C0[0],v[4][1]-C0[1])>RAD: continue
        p,ty,ed=basemodel(v[1])
        if not any(k in p for k in('rock','cliff','boulder','stone')) : continue
        b=border(p)
        if not b or not b[1]: continue
        V,E=b; A=mat(v[4],v[5]).reshape(3,4); P=V@A[:,:3].T+A[:,3]
        ext=P.max(0)-P.min(0)
        if ext.max()<150: continue
        L_=0; mx=0; at=None
        for a,c in E:
            m=(P[a]+P[c])/2; g=ground(m[0],m[1])
            if g is None: continue
            h=m[2]-g
            if h>4: 
                L_+=np.linalg.norm(P[a]-P[c])
                if h>mx: mx=h; at=m
        if L_>20: out.append((round(L_),round(mx,1),'%08x'%i,p.split('\\')[-1],[round(x) for x in v[4][:3]],round(v[5],2),[round(x) for x in at],[round(x) for x in ext]))
    out.sort(key=lambda o:-o[0]); print(len(out))
    for o in out[:60]: print(*o)
