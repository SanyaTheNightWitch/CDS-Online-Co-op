# The game's buffered read (0x4BDD10 / 0x4BDE20 / 0x4BDE50) and open (0x4BD8A0), replayed on the real files.
import os,struct,glob
G=os.environ['GD']; cat=open(G+'/catalog.dat','rb').read()
TEXT=[(n,)+struct.unpack_from('<II',cat,4+12*i) for i,n in enumerate(('GenStrs','PCStrs','InvStrs','TitleStrs','MPStrs'))]
class F:
    def __init__(s): s.buf=b'';s.start=0;s.phys=0;s.flags=1;s.arcpos=0
    def open(s,disk,base,size,fix,data=None):
        if fix and not disk and not s.flags&1: s.buf=b'';s.start=0;s.phys=-1
        s.flags=0 if disk else 1; s.disk=data; s.dpos=0; s.base=base; s.size=size; s.pos=0
        if disk: s.buf=b'';s.start=0;s.phys=0
    def fill(s,o):
        src=s.disk if not s.flags&1 else cat
        if o!=s.phys:
            if s.flags&1: s.arcpos=o
            else: s.dpos=o
            s.phys=o
        p=s.arcpos if s.flags&1 else s.dpos
        s.buf=src[p:p+0x8000]; s.start=s.phys; s.phys+=len(s.buf)
        if s.flags&1: s.arcpos+=len(s.buf)
        else: s.dpos+=len(s.buf)
    def read(s):
        out=b''
        while len(out)<s.size:
            o=s.base+s.pos-s.start
            if o<0 or o>=len(s.buf): s.fill(s.base+s.pos); o=0
            c=s.buf[o:o+s.size-len(out)]
            if not c: break
            out+=c; s.pos+=len(c)
        if s.flags&1==0: s.phys=0
        return out
def start(lua,fix):
    f=F(); f.open(False,TEXT[4][1],TEXT[4][2],fix); f.read()
    d=open(lua,'rb').read()
    f.open(True,0,len(d),fix,d); assert f.read()==d
    bad=[]
    for n,o,z in TEXT:
        f.open(False,o,z,fix)
        if f.read()!=cat[o:o+z]: bad.append(n)
    return bad
for label,root in (('before the sandbox','pmk/before-sandbox/Mods'),('installed now',G+'/Mods')):
    for fix in (False,True):
        r=[start(p,fix) for p in sorted(glob.glob(root+'/VehicleSpawner*/vs_*.lua'))]
        print(label,'| fix' if fix else '| no fix',len(r),'scripts, broken starts:',sum(map(bool,r)),r[0])
