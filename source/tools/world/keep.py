# keep.py: leaves out what may hang or lie hidden on purpose in New Vegas
import json,sys,os,re; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from scene import *
P=os.path.dirname(os.path.abspath(__file__))+'/../fixes/fixes/world/things.json'; J=json.load(open(P)); n=[0,0]
WORLDS={'TestMap01','HeightTest01','NVDLC01TestMap01'}
NEVER=re.compile('Surgical|Boulder|Clipboard|Traffic|StreetCamera|Hall?Lite|HallLite|Light|Lamp|Lantern|Chandel|Sign|Hang|Rope|Chain|Hook|Wire|Cable|Banner|Flag|Curtain|Poster|Picture|DeskPad',re.I)
TOOL=re.compile('Fork|Spoon|Knife|Hammer|Wrench|Pencil|Cigarette01|Ashtray|BurnedBook|Skull|Pan|Pot|Weap|Plate|Mug',re.I)
def ok(i,d):
    v=REFS[i]; k=basemodel(v[1]); nm=k[2]
    if db.G[v[3]][-1].ed in WORLDS if v[3] else False: return False
    if NEVER.search(nm): return False
    if TOOL.search(nm) and d>12: return False
    return d<=(80 if re.search('Tree|Yucca|Cactus|Bush|Mesquite|Sage|Fungus|Rock',nm) else 45 if k[1]!='STAT' or 'Car' in nm or 'Truck' in nm else 30)
D=[]
for g,d in J['down']:
    if all(ok(i,d) for i in g): D.append([g,d])
    else: n[0]+=len(g)
U=[[i,d] for i,d in J['up'] if basemodel(REFS[i][1])[1]!='WEAP' and d<=45 and not(REFS[i][3] and db.G[REFS[i][3]][-1].ed in WORLDS)]
n[1]=len(J['up'])-len(U); J=dict(down=D,up=U); json.dump(J,open(P,'w')); print('left out',n,'; stay',sum(len(g) for g,d in D),len(U))
