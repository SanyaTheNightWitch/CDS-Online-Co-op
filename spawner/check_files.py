# every file the spawnable vehicles need, level by level: is it in the level's archive or in its .uses list?
import sys,os,glob,re,collections
sys.path[:0]=['pmk/repo']
from conflict_ds_tools import evo,levelscene
M=(sys.argv[1] if len(sys.argv)>1 else os.environ['G']+'/Mods')+'/'
X='pmk/ext/'; ext={d.lower():{f.upper() for f in os.listdir(X+d)} for d in os.listdir(X) if os.path.isdir(X+d)}
where=collections.defaultdict(list)
for d in sorted(ext):
    if d not in('_editor_cache','catalog','chardata'):
        for f in ext[d]: where[f].append(d)
cat=collections.defaultdict(lambda:collections.defaultdict(list))
for t in('VEHICLE','VEHWPNS','WEAPS'):
    for l in open(X+'catalog/%s.TXT'%t,errors='replace').read().splitlines():
        c=[x.strip() for x in l.split(',')]
        if c[0]: cat[t][c[0].upper()].append(c)
UW=collections.defaultdict(list)
for l in open(X+'catalog/UNITWPNS.TXT',errors='replace'):
    c=[x.strip() for x in l.split(',')]
    if len(c)>2 and c[2]=='WEAPON' and c[1].upper().startswith('IR_WPN'): UW[c[0].upper()].append(c[1])
SHADOW={5:'ANTITANK_SHADOW',2:'SNIPER_SHADOW',3:'PISTOL_SHADOW'}
KIND=('.EVO','.DDS','.PRB','.DYN','.PRS')
memo={}
def path(f): return X+where[f][0]+'/'+f
def kids(f):
    if f in memo: return memo[f]
    o=set()
    if f.endswith('.EVO'):
        for n in evo.read(path(f)):
            for h,t in n.textures:
                t=os.path.splitext(t.upper())[0]+'.DDS'
                o.add(t)
    elif f.endswith('.DYN'):
        for w in re.findall(r'[A-Za-z_][\w\-]+',open(path(f),errors='replace').read()):
            for k in('.EVO',):
                if w.upper()+k in where: o.add(w.upper()+k)
    memo[f]=o; return o
def need(names):
    todo=[]; 
    for w in names:
        w=os.path.splitext(w.upper())[0] if re.search(r'\.(png|bmp|evo|dds|pi2)$',w,re.I) else w.upper()
        todo+=[w+k for k in KIND if w+k in where]
    seen=set()
    while todo:
        f=todo.pop()
        if f in seen: continue
        seen.add(f)
        if f in where: todo+=kids(f)
    return seen
uses=lambda p:{l.split(None,1)[1].strip().upper() for l in open(p) if l.startswith('file ')}
glob_uses=set().union(*(uses(p) for p in glob.glob(M+'OpenLoadout/*.uses')))
class F:
    def find(self,n,e): return next((p for p in glob.glob(X+'*/*') if os.path.basename(p).upper()==n.upper()),None)
bad=collections.defaultdict(list); n=0; F=F()
envs={os.path.basename(p).upper():p for p in glob.glob(X+'*/*.ENV')}
class FF:
    def find(self,n,e): return envs.get(n.upper()) or envs.get(n.upper()+'.ENV')
for p in sorted(glob.glob(M+'VehicleSpawner/*.envpatch')):
    lv=os.path.basename(p)[3:-9].lower(); have=ext[lv]|ext.get('chardata',set())|uses(p[:-9]+'.uses')|glob_uses|{f.upper() for f in os.listdir(M+'VehicleSpawner')}
    for r in levelscene.read_scene(p,FF()).find('HLOI'):
        if not str(r.get('stat') or '').startswith('VS_'): continue
        u=str(r['unit']).upper(); names=[str(r['model'])]
        for row in cat['VEHICLE'][u]: names+=row[1:]
        for g in cat['VEHWPNS'][u]:
            for w in cat['WEAPS'][g[1].upper()]:
                names+=w[1:]+[{'ANTI TANK':'ANTITANK_SHADOW','MACHINE GUN':'RIFLE_SHADOW'}.get(w[5].upper(),'RIFLE_SHADOW')]
        if str(r['stat']).startswith('VS_SOLDIER'):       # his gear, his gun
            names+=[str(r['link%d.b'%k]) for k in range(r.get('link_count') or 0)]
            for g in [r['kit0.item']] if r['kit_count'] else UW[u]:
                for w in cat['WEAPS'][g.upper()]: names+=w[1:]
        for f in need(names):
            n+=1
            if f not in have: bad[f].append((lv,str(r['stat']),'in '+str(where.get(f,['nowhere'])[:2])))
print(n,'files checked,',len(bad),'missing')
for f,l in sorted(bad.items()): print(f,sorted({a for a,_,_ in l}),sorted({b for _,b,_ in l}),l[0][2])
