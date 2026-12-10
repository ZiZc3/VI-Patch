import re,struct,sys
SRC='patches.h.orig'; DST='../patches.h'      # run in src/breast
t=open(SRC,newline='').read()
def j(s):
    h=0
    for c in s.encode():
        h=(h+c)&0xffffffff; h=(h+(h<<10))&0xffffffff; h^=h>>6
    h=(h+(h<<3))&0xffffffff; h^=h>>11; return (h+(h<<15))&0xffffffff
P=0x400000
# ---- layout
RR0=0xe7c5a00            # rowrecs 80 B (bss tail; the data-segment gap 0x9ec9bd0 is used by the game)
T2=0xe7c5c30             # text table 2
ST0=0xe7c56d0            # state records 104 B (5 x 0x68 = 0x208)
TAB=0xe7c5900            # new ROWTAB (32 slots)
VAL0=0xe7c7d5c           # values
SEC_H=j('vip_section_body'); SEC_I=11
SEC_MH=j('vip_section_mandy'); SEC_MI=10         # section "Mandy" (index 10 = above Body 11)
DESC_B='0 = game default (untouched), 1 and up = LeonidaMenu step.'
# (key, title, desc key, desc text, section hash, section index, ordinal, initial max)
ROWS=[
 ('vip_breast_cosmetic','Breast Cosmetic Volume','vip_breast_desc',DESC_B,SEC_H,SEC_I,970,32),
 ('vip_breast_spacing','Breast Spacing','vip_breast_desc',DESC_B,SEC_H,SEC_I,969,32),
 ('vip_breast_height','Breast Height','vip_breast_desc',DESC_B,SEC_H,SEC_I,968,32),
 ('vip_breast_volume','Breast Volume','vip_breast_desc',DESC_B,SEC_H,SEC_I,967,32),
 ('vip_breast_lift','Breast Lift','vip_breast_desc',DESC_B,SEC_H,SEC_I,966,32),
 ('vip_mandy_hair','Mandy Hair Style','vip_mandy_hair_desc','0 = keep the current hair, 1-3 = her hair styles (the hairs saved in mandyhair.txt).',SEC_MH,SEC_MI,974,9),
 ('vip_mandy_outfit','Mandy Outfit','vip_mandy_outfit_desc','0 = untouched, 1 and up = the n-th ready outfit of the current character (Mandy: 1-9, LeonidaMenu Ready outfits order).',SEC_MH,SEC_MI,975,9),
]
ST_EXTRA=[0xe7c5520,0xe7c5588]            # state records of rows 5, 6 (free bss gap after the own-block loader, 0xE7C5518..0xE7C5600)
def STADDR(i): return ST0+0x68*i if i<5 else ST_EXTRA[i-5]
def rowrec(sec_h,sec_i,title,desc,ordn,maxv):
    b=bytearray(80)
    b[0:8]=bytes.fromhex('feedc8f2feedc8f2')
    struct.pack_into('<II',b,8,sec_h,sec_i)
    struct.pack_into('<II',b,0x10,title,desc)
    struct.pack_into('<I',b,0x18,1)
    struct.pack_into('<I',b,0x24,ordn)
    struct.pack_into('<II',b,0x2c,maxv,1)
    return bytes(b)
def state(B,val_rva,rr_rva,ident,typ):
    b=bytearray(104)
    struct.pack_into('<Q',b,0x00,B+0x18+P)
    struct.pack_into('<Q',b,0x10,val_rva+P)
    struct.pack_into('<Q',b,0x18,0x0a691370)
    struct.pack_into('<Q',b,0x20,B+0x28+P)
    struct.pack_into('<Q',b,0x28,B+0x58+P)
    struct.pack_into('<I',b,0x40,ident)
    b[0x44]=typ; b[0x46]=1; b[0x48]=0xff; b[0x49]=0xff
    struct.pack_into('<Q',b,0x58,0x0a2ca070)
    struct.pack_into('<Q',b,0x60,rr_rva+P)
    return bytes(b)
# ---- self-check: regenerate Dismemberment (row 22) and compare with the shipped bytes
L={}
for m in re.finditer(r'\{0x([0-9a-f]+),\s*(\d+),\s*"([0-9a-f]*)",\s*"([0-9a-f]*)"\}',t):
    L[int(m.group(1),16)]=(int(m.group(2)),bytes.fromhex(m.group(4)),m.group(0))
dm_rr=rowrec(0x3d2ec937,9,j('vip_dismember'),0xfdbce8d9,972,100)
assert dm_rr==L[0x9ec9b80][1], 'rowrec format mismatch'
dm_st=state(0xe7c5668,0xe7c7d58,0x9ec9b80,0x1ddf3dd8,6)
assert dm_st==L[0xe7c5668][1], 'state format mismatch'
g_st=state(0xe7c5600,0xe7c7d54,0x9ec9b30,0x30256264,0)
assert g_st==L[0xe7c5600][1], 'state (bool) format mismatch'
print('row/state formats reproduce the shipped Dismemberment + Gore Dead Bodies records byte for byte')
# ---- text strings
texts=[('sec',SEC_H,'Body'),('sec',SEC_MH,'Mandy')]
seen_d=set()
for key,title,dk,dt,_,_,_,_ in ROWS:
    texts.append(('t',j(key),title))
    if dk not in seen_d: seen_d.add(dk); texts.append(('d',j(dk),dt))
# stock text hashes must not collide
stock=set()
blob=bytearray(0x9ecbae2-0x9eca400)
for a,(n,b,_) in L.items():
    if 0x9eca400<=a<0x9ecbae2: blob[a-0x9eca400:a-0x9eca400+n]=b
cnt=struct.unpack('<I',blob[:4])[0]
for i in range(cnt): stock.add(struct.unpack('<I',blob[8+16*i:12+16*i])[0])
for _,h,_ in texts: assert h not in stock,'hash collision %08x'%h
nt=len(texts)
tab=bytearray(8+16*nt); struct.pack_into('<I',tab,0,nt)
desc=bytearray(16*nt)
strs=bytearray(); sp=T2+len(tab)+len(desc)
for i,(k,h,s) in enumerate(texts):
    struct.pack_into('<IIQ',tab,8+16*i,h,0,T2+len(tab)+16*i+P)
    struct.pack_into('<QQ',desc,16*i,0x0a2cada8,sp+len(strs)+P)
    strs+=s.encode()+b'\0'
T2BLOB=bytes(tab)+bytes(desc)+bytes(strs)
print('text blob %d B at %#x..%#x (room: %d B)'%(len(T2BLOB),T2,T2+len(T2BLOB),0xe7c6000-T2-len(T2BLOB)))
assert T2+len(T2BLOB)<=0xe7c6000, 'text blob too big'
# ---- records
rrs=[];sts=[];rowlines=[]
for i,(key,title,dk,dt,sh,si,od,mx) in enumerate(ROWS):
    rr=RR0+0x50*i; B=STADDR(i)
    rrs.append(rr); sts.append(B)
    rowlines.append([(rr,rowrec(sh,si,j(key),j(dk),od,mx)),(B,state(B,VAL0+4*i,rr,j(key+'_id'),6))])
# ROWTAB: all 23 shipped state records + ours + 0
old=L[0xe7c72c0][1]; ptrs=[struct.unpack('<Q',old[k:k+8])[0] for k in range(0,192,8)]
ptrs=[p for p in ptrs if p]; assert len(ptrs)==23
assert TAB+256<=RR0 and ST0+0x68*5<=TAB and RR0+0x50*len(ROWS)<=T2 and len(ptrs)+len(ROWS)<=31
def tabfor(sub): return b''.join(struct.pack('<Q',p) for p in ptrs+[sts[i]+P for i in sub]).ljust(256,b'\0')
# list loader: lea rbx,[rip+disp] -> new table (the 4 disp bytes; stock g_names line 0x8f6b954 keeps the old table)
lb=L[0x8f6b954][1]; assert lb[6:9]==bytes.fromhex('488d1d'),lb[6:9].hex()
STOCK_DISP=lb[9:13]; NEW_DISP=struct.pack('<i',TAB-(0x8f6b954+6+7))
# lookup cave: not-found path jumps to the chain code (13 bytes at 0x8f6b8b1; stock = original prologue + jmp back)
chain=open('chain.bin','rb').read(); CH=0x8f6b660
cv=L[0x8f6b880][1]; off=0x8f6b8b1-0x8f6b880
STOCK_J=cv[off:off+13]; assert STOCK_J==bytes.fromhex('554889e541574156e98afafff8'),STOCK_J.hex()
NEW_J=b'\xe9'+struct.pack('<i',CH-(0x8f6b8b1+5))+b'\x90'*8
late=[(0x8f6b8b1,STOCK_J,NEW_J),(0x8f6b95d,STOCK_DISP,NEW_DISP)]
# ---- write patches.h
EOL='\r\n' if '\r\n' in t else '\n'
def fmt(rva,new,orig=None,comment=''):
    orig=orig if orig is not None else b'\0'*len(new)
    return '  {0x%x, %d, "%s", "%s"},%s'%(rva,len(new),orig.hex(),new.hex(),comment)+EOL
def variant(sub):
    lines=[]
    for i in sub: lines+=rowlines[i]
    lines+=[(T2,T2BLOB),(TAB,tabfor(sub)),(CH,chain)]
    body=''.join(fmt(r,b) for r,b in lines)
    body+='  /* switch-over lines last (their originals are the 1.9.5 bytes of "Unlock hidden settings", which has to be applied first): */'+EOL
    body+=''.join(fmt(r,n,o) for r,o,n in late)
    return body,len(lines)
BREAST=[0,1,2,3,4]; MANDY=[5]     # the Mandy Outfit row (6) is not in the menu any more (1.9.15); the hair row stays
blk=''
for name,sub,cmt in (('gBR',BREAST,'Breast settings (vipatch.txt "Breast settings", default 0): the VI-PATCH > Body rows (Breast Cosmetic Volume / Spacing / Height / Volume / Lift)'),
                     ('gMO',MANDY,'Mandy outfits & hair (vipatch.txt "Mandy outfits & hair", default 0): the VI-PATCH > Mandy row (Mandy Hair Style; the Mandy Outfit row is not in the menu)'),
                     ('gBM',BREAST+MANDY,'Both of the above on (the payload applies this one instead of gBR + gMO; not a vipatch.txt group)')):
    body,nl=variant(sub); lines=[None]*nl
    blk+=('/* '+cmt+': row records, state records,'+EOL+
          '   the text table 2 + its lookup chain, the new row list. Needs "Unlock hidden settings". Caves and data first, the two jumps last. */'+EOL+
          'static const struct pline %s[] = {'%name+EOL+body+'};'+EOL)
# engine (own block, written by the payload when a breast row is first set)
eng=open('breast.bin','rb').read(); a=0xE804000; elines=''
for k in range(0,len(eng),2000):
    c=eng[k:k+2000]; elines+=fmt(a+k,c)
hook_new=b'\xe8'+struct.pack('<i',0xE804000-(0x6b5d311+5))
elines+=fmt(0x6b5d311,hook_new,bytes.fromhex('e83a3d4af9'),'   /* GET_ENTITY_COORDS handler: script-lock call -> engine entry (last line: live-safe) */')
blk+=('/* Body Shape engine (payload only, own block RVA 0xE804000): runs on the script thread via the GET_ENTITY_COORDS handler lock call.'+EOL+
      '   State block RVA 0xE806000 (BS_t, breast/breast.c). Written when a breast row first shows; the lines are code first, hook last. */'+EOL+
      'static const struct pline gBSE[] = {'+EOL+elines+'};'+EOL)
t2=t
i=t2.index('static const struct pline gNB[]'); t2=t2[:i]+blk+t2[i:]
# group entry right after "Unlock hidden settings"
m=re.search(r'  \{"Unlock hidden settings", 1, [^\r\n]*\},\r?\n',t2); assert m
t2=t2[:m.end()]+'  {"Breast settings", 0, sizeof gBR / sizeof gBR[0], gBR},'+EOL+'  {"Mandy outfits & hair", 0, sizeof gMO / sizeof gMO[0], gMO},'+EOL+t2[m.end():]
# defines
d=''
for k,(key,title,*_) in enumerate(ROWS):
    d+='#define OWNTOG_TITLE_%d 0x%XU   /* rowrec title word of row %d (%s) */'%(23+k,rrs[k]+0x10,23+k,title)+EOL+'#define OWNTOG_VAL_%d 0x%XU'%(23+k,VAL0+4*k)+EOL
m=re.search(r'#define OWNTOG_VAL_22 0xE7C7D58u\r?\n',t2); t2=t2[:m.end()]+d+t2[m.end():]
open(DST,'w',newline='').write(t2); print('patches.h written; rowrecs',[hex(x) for x in rrs],'states',[hex(x) for x in sts],'engine %d B'%len(eng))
