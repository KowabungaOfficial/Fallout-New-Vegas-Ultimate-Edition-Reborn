from fixlib import *
import db as _db
group('Quests and rules')
# --- the add-on's own system of encounters waits for ever for a box that its last quest deletes
fix('Old World Blues: enemies went on appearing in the Big MT only until the way into the Forbidden Zone was cleared: the place where some of them came from was deleted while the script still waited for its answer')
script('NVDLC03MQ05',('NVDLC03EncBox02REF.Disable\n','''If ( NVDLC03Enc.rBoxOne == NVDLC03EncBox02REF )
Set NVDLC03Enc.rBoxOne to NVDLC03Enc.rBoxTwo
Set NVDLC03Enc.rBoxTwo to NVDLC03EncBox02REF
Endif
If ( NVDLC03Enc.rBoxTwo == NVDLC03EncBox02REF )
Set NVDLC03Enc.rBoxTwo to 0
Set NVDLC03Enc.iEncounterTwo to 0
Set NVDLC03Enc.iEncounterEnd to 0
Set NVDLC03Enc.bEncounterCleanUp to 0
If ( NVDLC03Enc.iEncounterNumber >= 1 )
Set NVDLC03Enc.iEncounterNumber to ( NVDLC03Enc.iEncounterNumber - 1 )
Endif
Endif
NVDLC03EncBox02REF.Disable
'''),piece=40)
fix('A new game: the clock said 11 at night when Doc Mitchell wakes you, with the morning light in his windows')
script('VCG00',('Set GameHour to 23\n','Set GameHour to 7\n'),piece=0)
fix('Geckos, mantises, super mutants, yao guai and some dogs could not swim, although they have the movements for it')
_n=0
for _r in _db.T['CREA']:
    _m=_r.str('MODL').lower()
    if not any(k in _m for k in('creatures\\nvgecko\\','creatures\\nvmantis\\','creatures\\smspinebreaker\\','creatures\\dog\\','creatures\\yaoguai\\')): continue
    _v=_r.get('ACBS'); _f=struct.unpack_from('<I',_v)[0]
    if _f&0x10 or not _f&0x40: continue
    num(_r.id,'ACBS',0,'I',_f,_f|0x10); _n+=1
print('swimmers',_n)
fix('Gun Runners\' Arsenal: most deathclaws did not count for the challenge Deathclaw Pro Hunter')
def _claws():
    l=_db.W(0x5000a44); have={l.ref(x) for x in l.all('LNAM')}; add=[r.id for r in _db.T['CREA'] if r.id>>24==0 and ('deathclaw' in r.str('MODL').lower() or 'deathclaw' in r.ed.lower()) and r.id not in have and 'AudioTemplate' not in r.ed and 'DEAD' not in r.ed]
    s=S(l)
    for i in sorted(add): s.append(['LNAM',struct.pack('<I',fid(l,i))])
    print('deathclaws',len(add))
_claws()
group('World')
fix('The Strip: a sheet of water lay far under the ground, as wide as the land around the town, and was drawn with every picture although nobody can ever see it')
num('TheStripWorldNew','DATA',0,'B',1,0x11)          # the same in Freeside, Boulder City, the villa and the Divide changes nothing: measured
