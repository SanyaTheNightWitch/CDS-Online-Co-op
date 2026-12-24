import sys,os,glob,struct,re,collections
sys.path[:0]=['pmk/repo']
from conflict_ds_tools import sound,levelscene
G=os.environ['G']; M=os.environ.get('MODS',G+'/Mods')+'/VehicleSpawner/'
K=sound.bank_key
caches={os.path.basename(p).lower()[:-4]:sound.chunks(open(p,'rb').read()) for p in sorted(glob.glob(G+'/*.sch'))}
def banks(cl): return {struct.unpack_from('<I',c,8)[0]:bytes(c) for t,c in cl if t==b'BANK'}
B={n:banks(c) for n,c in caches.items()}; SM={n:set(sound.samples(c)) for n,c in caches.items()}
allids=set().union(*SM.values())
cat={}
for t in('VEHICLE','VEHWPNS','WEAPS'):
    for l in open('pmk/ext/catalog/%s.TXT'%t,errors='replace').read().splitlines():
        c=[x.strip() for x in l.split(',')]
        if c[0]: cat.setdefault(t,{}).setdefault(c[0].upper(),[]).append(c)
UW=[[x.strip() for x in l.split(',')] for l in open('pmk/ext/catalog/UNITWPNS.TXT',errors='replace') if l.count(',')>1]
def guns(u):
    o=[]
    for r in cat['VEHWPNS'].get(u.upper(),[]):
        for w in cat['WEAPS'].get(r[1].upper(),[]):
            if len(w)>63 and w[63] not in('','-1'): o.append(w[63])
    return o
W={'HUMVEE','HUMVEETOWMG','SAS_LANDROVER_WITH_MILAN_SAW','US_TRUCK','URAL375_CLOSED'}
# packs: first cache (by name) with the bank + the samples it names, added to every level
packs={}
for p in glob.glob(M+'*.uses'):
    for l in open(p):
        if l.startswith('bank '): packs[l.split()[1]]=None
for b in packs:
    n=next((n for n in B if K(b) in B[n]),None); assert n,b
    packs[b]=(n,set(sound.bank_samples(bytearray(B[n][K(b)]),sound.samples(caches[n]))))

import pathlib
class F:
    def find(self,n,e):
        for p in glob.glob('pmk/ext/*/*'):
            if os.path.basename(p).upper()==n.upper(): return p
tot=collections.Counter(); bad=[]; miss=collections.defaultdict(set)
lvs=sorted(os.path.basename(p)[3:-9].lower() for p in glob.glob(M+'*.envpatch')); assert len(lvs)==18
exts={}
for d in os.listdir('pmk/ext'): exts[d.lower()]={f.upper() for f in os.listdir('pmk/ext/'+d)}
for lv in lvs:
    env=levelscene.read_scene(M+'VS_%s.envpatch'%lv.upper(),F())
    orig=levelscene.envmod.EnvFile.read(open(F().find(lv+'.env',()),'rb').read()) 
    listed={l.split()[1] for l in open(M+'VS_%s.uses'%lv.upper()) if l.startswith('bank ')}
    have=set(B[lv]); ids=set(SM[lv])
    own=have|{K(b) for b in listed}
    for b,(n,i) in packs.items(): have.add(K(b)); ids|=i
    lua=open(M+'vs_%s.lua'%lv).read()
    pool=0; row=[]
    for r in env.find('HLOI'):
        st=str(r.get('stat') or ''); u=str(r.get('unit') or '')
        ours=st.startswith('VS_')
        g=guns(u); 
        if st.startswith('VS_SOLDIER'):
            tot['soldier']+=1; k=[r['kit0.item']] if r['kit_count'] else [x[1] for x in UW if x[0].upper()==u.upper() and x[2]=='WEAPON'][:1]
            for b in ['Iraqi_soldier']+[w[63] for g_ in k for w in cat['WEAPS'][g_.upper()] if len(w)>63]:
                if K(b) not in own: bad.append((lv,'soldier',u,b))
        if u.upper() not in cat['VEHICLE']: continue
        for b in g:
            tot['gun']+=1
            if K(b) not in own: bad.append((lv,'gun',ours,u,b))
        if ours:
            pool+=1; m=str(r['model']).upper().replace('.EVO',''); fl=int(r['flags'])
            e='Wheels' if m in W else 'Tracks'; tot['engine']+=1
            if K(e) not in own: bad.append((lv,'engine',u,e))
            if m!='ZSU23' and (not fl&0x200000 or fl&0x20000): bad.append((lv,'flags',u,hex(fl)))
            row.append(m)
        else: tot['campaign vehicles']+=1
    # samples behind each bank used here
    for b in list(listed)+['Wheels','Tracks']:
        src=next(n for n in B if K(b) in B[n]); c=B[src][K(b)] if K(b) not in B[lv] else B[lv][K(b)]
        need=set(sound.bank_samples(bytearray(c),dict.fromkeys(allids))); tot['samples']+=len(need)
        if need-ids or not need: bad.append((lv,'samples',b,[hex(x) for x in need-ids]))
    ev=0
    for r in env.find('ENVSND'):
        ev+=1
    print('%-11s vehicles to spawn %d, borrowed %s'%(lv,pool,' '.join(sorted(listed))))
    if pool!=18: bad.append((lv,'pool',pool))
print(dict(tot)); print('PROBLEMS',len(bad))
for b in bad: print(b)
eb=K('Emirs_Bodyguard'); print('Emirs_Bodyguard in',[n for n in B if eb in B[n]])
