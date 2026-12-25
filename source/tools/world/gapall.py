# every rock outdoors whose open underside can be seen hanging over the ground
exec(open('/tmp/gap.py').read().split("if __name__=='__main__':")[0])
import multiprocessing as mp,cv2
from floatfind import place
KEY=('rock','boulder','cliff'); NOT=('rubble','pile','debris','crushed','gravel','rocketsouv','rocket','rockwell','rocking','cave','cav','tun','rockit')
def groundw(w,x,y):
    cx,cy=int(math.floor(x/4096)),int(math.floor(y/4096)); h=land.H.get((w,cx,cy))
    if h is None: return None
    fx=(x-cx*4096)/128; fy=(y-cy*4096)/128; i=min(31,int(fx)); j=min(31,int(fy)); u=fx-i; v=fy-j
    a,b,c,d=h[j][i],h[j][i+1],h[j+1][i],h[j+1][i+1]
    if (i+j)&1==0: return a+(b-a)*u+(d-b)*v if u>=v else a+(d-c)*u+(c-a)*v
    return a+(b-a)*u+(c-a)*v if u+v<=1 else d+(c-d)*(1-u)+(b-d)*(1-v)
GRID=collections.defaultdict(list); ROCKS=[]
used={basemodel(v[1])[0] for v in REFS.values() if v[0]=='REFR' and v[3]}
for k in [k for k in GEO if k not in used]: del GEO[k]
import gc; gc.collect(); gc.freeze()
for i,v in REFS.items():
    if v[0]!='REFR' or not v[3]: continue
    GRID[(v[3],int(v[4][0]//2048),int(v[4][1]//2048))].append(i)
    p,ty,ed=basemodel(v[1])
    if ty=='STAT' and not v[6]&0x820 and any(k in p for k in KEY) and not any(k in p.split('\\')[-1] for k in NOT) and (v[3],int(v[4][0]//4096),int(v[4][1]//4096)) in land.H: ROCKS.append(i)
def hang(i,dz=0):
    v=REFS[i]; b=border(basemodel(v[1])[0])
    if not b or not b[1]: return None
    V,E=b; A=mat(v[4],v[5]).reshape(3,4); P=V@A[:,:3].T+A[:,3]; P[:,2]-=dz; ext=P.max(0)-P.min(0)
    if ext.max()<70 or ext.max()>2600: return None
    M=[]
    for a,c in E:
        for t in (.25,.75):
            m=P[a]*(1-t)+P[c]*t; g=groundw(v[3],m[0],m[1])
            if g is not None and 3<m[2]-g<70: M.append((m[0],m[1],g,m[2]-g,np.linalg.norm(P[a]-P[c])/2))
    return M,ext,P
def visible(w,M):
    """which of the gaps somebody who walks there can look into"""
    O=[];D=[];T=[];K=[]
    for k,(x,y,g,h,l) in enumerate(M):
        for az in range(0,360,30):
            a=math.radians(az)
            for dist in (170,):
                ex,ey=x+dist*math.cos(a),y+dist*math.sin(a); eg=groundw(w,ex,ey)
                if eg is None or abs(eg-g)>120: continue
                e=np.array([ex,ey,eg+110.]); q=np.array([x,y,g+h*.6]); d=q-e; n=np.linalg.norm(d); O.append(e);D.append(d/n);T.append(n-1.5);K.append(k)
    if not O: return set()
    t,i,tr,f=closest(np.array(O),np.array(D),np.array(T,'f4'),None,3); return {k for k,j in zip(K,i) if j<0}
def job(i):
    try:
        r=hang(i)
        if not r or not r[0]: return None
        M,ext,P=r; v=REFS[i]; w=v[3]; cx,cy=int(v[4][0]//2048),int(v[4][1]//2048)
        ids=[j for a in range(cx-2,cx+3) for b in range(cy-2,cy+3) for j in GRID.get((w,a,b),()) if 'marker' not in basemodel(REFS[j][1])[0]]
        lx,ly=int(math.floor(v[4][0]/4096)),int(math.floor(v[4][1]/4096)); lands=[(land.H[(w,a,b)],a,b) for a in range(lx-1,lx+2) for b in range(ly-1,ly+2) if (w,a,b) in land.H]
        I=place(ids,lands); s=visible(w,M)
        if not s: return None
        hs=[M[k][3] for k in s]; ln=sum(M[k][4] for k in s); mx=max(hs)
        # what stands on it
        on=[]
        for j in ids:
            if j==i: continue
            q=REFS[j]; x,y,z=q[4][:3]
            if P[:,0].min()<x<P[:,0].max() and P[:,1].min()<y<P[:,1].max():
                t,k,tr,f=closest(np.array([[x,y,z+30.]]),np.array([[0,0,-1.]]),60.,None,3)
                L_=[n for n,(a,b) in enumerate(I) if a==j]
                if k[0]>=0 and I[k[0]][0]==i: on.append((j,round(float(z+30-t[0]-z),1)))
        a=min((M[k] for k in s),key=lambda m:-m[3])
        return (i,round(mx,1),round(ln),[round(x) for x in a[:3]],[round(x) for x in ext],on)
    except Exception as e: return (i,repr(e))
if __name__=='__main__':
    print(len(ROCKS),collections.Counter(db.W(REFS[i][3]).ed for i in ROCKS).most_common(12))
    R=[]; START=0
    if os.path.exists('/tmp/rocks_part.pkl'): START,R=pickle.load(open('/tmp/rocks_part.pkl','rb'))
    ROCKS.sort(key=lambda i:(REFS[i][3],REFS[i][4][0]//4096,REFS[i][4][1]//4096)); t0=time.time()
    for n,i in enumerate(ROCKS):
        if n<=START and START: continue
        r=job(i)
        if r: R.append(r)
        if n%2000==0: print(n,len(R),round(time.time()-t0),flush=True); pickle.dump((n,R),open('/tmp/rocks_part.pkl','wb'))
    pickle.dump(R,open('/tmp/rocks.pkl','wb')); print(len(R),'visible')
