from fixlib import *
import db as _db
group('Quests and rules')
# --- in the entry for "Damage Threshold against a hit" the questions go to: 0 who is hit, 1 who hits, 2 the weapon (0x9b6076)
def _entry(x,n,fn):
    def f(r):
        s=S(r); k=[i for i,q in enumerate(s) if q[0]=='PRKE'][n]; e=next(i for i in range(k,len(s)) if s[i][0]=='PRKF'); d=next(q for q in s[k:e] if q[0]=='DATA')
        if d[1][0]!=0x38: raise Bad('%r entry %d is no Damage Threshold'%(r,n))
        fn(s,k,e)
    each(x,f)
def _tab(old,new):
    def f(s,k,e):
        q=[q for q in s[k:e] if q[0]=='PRKC' and q[1][0]==old]
        if len(q)!=1: raise Bad('no such question')
        q[0][1]=bytes([new])
    return f
fix('In Shining Armor (Dead Money) never did anything: the perk asked for a kind of weapon that does not exist, and asked the attacker for it instead of his weapon. The part for reflecting eyewear was in a second perk that nobody gave you')
_entry('NVDLC01InShiningArmor',0,_tab(1,2)); cond('NVDLC01InShiningArmor','IsWeaponSkillType 2 == 1','IsWeaponSkillType 34 == 1')
def _eyes(r):
    s=S(r); o=_db.E('NVDLC01InShiningArmorEyewear'); q=[[t,v] for t,v in o.S]; k=next(i for i,x in enumerate(q) if x[0]=='PRKE'); e=next(i for i,x in enumerate(q) if x[0]=='PRKF'); q=q[k:e+1]
    skill=[x[1] for x in s if x[0]=='CTDA'][-1]
    c=[x for x in q if x[0]=='CTDA']; assert len(c)==2; c[1][1]=skill; p=[x for x in q if x[0]=='PRKC' and x[1][0]==1]; assert len(p)==1; p[0][1]=bytes([2])
    i=max(i for i,x in enumerate(s) if x[0]=='PRKF')+1; s[i:i]=q
each('NVDLC01InShiningArmor',_eyes)
fix('Fight the Power! (Honest Hearts) and Marked (Lonesome Road): their protection against people in the armor of the great powers and against Marked Men never worked, because the perk looked for the armor and for the face on the attacker\'s weapon')
_entry('NVDLC02FightThePower',0,_tab(2,1)); _entry('NVDLC04MarkedPerk',1,_tab(2,1))
def _share(s,k,e):          # ten per cent more of nothing is nothing: the entry adds to what others gave, and starts at 0. Now it adds a tenth of your own
    for q in s[k:e]:
        if q[0]=='DATA': assert q[1]==bytes([0x38,3,3]); q[1]=bytes([0x38,5,3])
        elif q[0]=='EPFT': assert q[1]==b'\1'; q[1]=b'\2'
        elif q[0]=='EPFD': q[1]=struct.pack('<ff',0.1,76.0)
_entry('NVDLC04MarkedPerk',1,_share)
text('NVDLC04MarkedPerk','DESC','+10% Damage Resistance','+10% Damage Threshold')
fix('Weapons that a perk\'s text covers did not count for it. Laser Commander: Recharger Rifle, Recharger Pistol, the Van Graffs\' laser rifle, the missing laser pistol; The Professional: That Gun, the missing laser pistol; Old Vaquero: That Gun')
member('LaserCommanderWeaponsList','WeapNVRechargerRifle','WeapNVRechargerPistol','VFSWeapLaserRifleVanGraff','HVMissingLaserPistol')
member('TheProfessionalWeaponsList','WeapNVThatGun','HVMissingLaserPistol')
member('OldVaqueroWeapons','WeapNVThatGun')
