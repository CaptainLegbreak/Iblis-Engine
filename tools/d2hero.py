#!/usr/bin/env python3
"""Test-character editor for 1.14d saves (.d2s version 96), for the drive tests (tools/x64_drive.py).

    python3 tools/d2hero.py show FILE
    python3 tools/d2hero.py edit SRC DST [name=X] [level=N exp=N] [str=N dex=N vit=N ene=N] [hp=N maxhp=N mana=N ...]
                                         [gold=N] [skill:NAME_OR_ID=N ...] [allwp]

SRC may be a character the game has just created (the 335-byte save of a character never played): the quest,
waypoint, intro, stats, skills and item sections are written for it, laid out as PlrSave2.cpp reads them, and its
new-character flag is cleared so the loader reads them. Skills are named as in skills.txt's skill column (Fire Wall,
Shape Shifting for Lycanthropy, Wearwolf). Items are kept as they are; a completed blank has none. D2TABLES points at
a folder with the 1.14d skills.txt.
"""
import struct, sys, csv, os
TBL=os.environ.get('D2TABLES','/home/claude/tables114d')   # folder of the 1.14d .txt tables (skills.txt); the user's own, never committed
STATS={0:('str',10),1:('ene',10),2:('dex',10),3:('vit',10),4:('statpts',10),5:('newskills',8),
6:('hp',21),7:('maxhp',21),8:('mana',21),9:('maxmana',21),10:('stamina',21),11:('maxstamina',21),
12:('level',7),13:('exp',32),14:('gold',25),15:('goldbank',25)}
BYNAME={v[0]:k for k,v in STATS.items()}
class BR:
    def __init__(s,b,p): s.b=b; s.p=p*8
    def r(s,n):
        v=0
        for i in range(n):
            v|=((s.b[s.p>>3]>>(s.p&7))&1)<<i; s.p+=1
        return v
class BW:
    def __init__(s): s.bits=[]
    def w(s,v,n): s.bits+=[(v>>i)&1 for i in range(n)]
    def bytes(s):
        out=bytearray((len(s.bits)+7)//8)
        for i,x in enumerate(s.bits): out[i>>3]|=x<<(i&7)
        return bytes(out)
def complete(b):
    if len(b)>=767 and b.find(b'gf',765)==765: return b
    b=bytearray(b[:335]).ljust(335,b'\0')
    b+=b'Woo!'+struct.pack('<IH',6,298)+bytes(96*3)
    ws=b'WS'+struct.pack('<IH',1,0x50)
    for d in range(3): ws+=bytes([2,1,1,0,0,0,0])+bytes(17)   # Rogue Encampment wp
    b+=ws+b'\x01w'+struct.pack('<H',0x34)+bytes(48)
    assert len(b)==765,len(b)
    cls=b[40]
    base={0:(20,15,25,20,50,15,84),1:(10,35,25,10,40,35,74),2:(15,25,25,15,45,25,79),3:(25,15,20,25,55,15,89),
          4:(30,10,20,25,55,10,92),5:(15,20,22,25,55,20,84),6:(20,25,20,20,50,25,95)}[cls]
    w=BW()
    for i,v in [(0,base[0]),(1,base[1]),(2,base[2]),(3,base[3]),(6,base[4]<<8),(7,base[4]<<8),(8,base[5]<<8),(9,base[5]<<8),(10,base[6]<<8),(11,base[6]<<8),(12,1)]:
        w.w(i,9); w.w(v,STATS[i][1])
    w.w(0x1FF,9)
    b[36]&=~1   # no longer a new character: the loader reads the sections
    b+=b'gf'+w.bytes()+b'if'+bytes(30)+b'JM\0\0'+b'JM\0\0'+b'jf'+b'kf\0'
    b[43]=1
    return b
def parse(b):
    assert b[:4]==b'\x55\xaa\x55\xaa' and struct.unpack_from('<I',b,4)[0]==96
    gf=b.index(b'gf',765); stats={}; r=BR(b,gf+2)
    while True:
        i=r.r(9)
        if i==0x1FF: break
        stats[i]=r.r(STATS[i][1])
    end=(r.p+7)//8; assert b[end:end+2]==b'if'
    return gf,stats,end
def skill_ids(cls):
    # 30 class skills in skills.txt order for charclass
    codes={0:'ama',1:'sor',2:'nec',3:'pal',4:'bar',5:'dru',6:'ass'}[cls]
    rows=list(csv.DictReader(open(TBL+'/skills.txt',encoding='latin1'),delimiter='\t'))
    return [(int(x['Id']),x['skill']) for x in rows if x.get('charclass')==codes][:30]
def checksum(b):
    b=bytearray(b); b[12:16]=b'\0\0\0\0'; c=0
    for x in b: c=((c<<1)|(c>>31))&0xFFFFFFFF; c=(c+x)&0xFFFFFFFF
    return c
def show(f):
    b=complete(open(f,'rb').read()); gf,st,end=parse(b); cls=b[40]
    print(b[20:36].split(b'\0')[0].decode(),'class',cls,'level',b[43])
    print({STATS[k][0]:(v>>8 if 6<=k<=11 else v) for k,v in st.items()})
    sk=b[end+2:end+32]
    print({n:sk[i] for i,(sid,n) in enumerate(skill_ids(cls)) if sk[i]})
def edit(src,dst,args):
    b=bytearray(complete(open(src,'rb').read())); gf,st,end=parse(b); cls=b[40]; sk=bytearray(b[end+2:end+32])
    ids=skill_ids(cls)
    for a in args:
        k,_,v=a.partition('=')
        if k=='name': b[20:36]=v.encode().ljust(16,b'\0')
        elif k=='allwp':   # all waypoints, all difficulties
            wp=b.index(b'WS',0x279)
            for d in range(3): b[wp+8+d*24+2:wp+8+d*24+7]=b'\xff\xff\xff\xff\x7f'
        elif k.startswith('skill:'):
            key=k[6:]; idx=next(i for i,(sid,n) in enumerate(ids) if str(sid)==key or n.lower()==key.lower()); sk[idx]=int(v)
        elif k in BYNAME:
            i=BYNAME[k]; n=int(v); st[i]=(n<<8) if 6<=i<=11 else n
            if k=='level': b[43]=n
        else: raise SystemExit('unknown '+a)
    w=BW()
    for i in sorted(st):
        if st[i]==0: continue
        w.w(i,9); w.w(st[i],STATS[i][1])
    w.w(0x1FF,9)
    nb=bytes(b[:gf+2])+w.bytes()+b'if'+bytes(sk)+bytes(b[end+32:])
    nb=bytearray(nb); struct.pack_into('<I',nb,8,len(nb)); struct.pack_into('<I',nb,12,checksum(nb))
    open(dst,'wb').write(nb); show(dst)
if __name__=='__main__':
    if sys.argv[1]=='show': show(sys.argv[2])
    else: edit(sys.argv[2],sys.argv[3],sys.argv[4:])
