import re,struct,subprocess
t=subprocess.run(['gcc','-E','-P','-x','c','-include','stdint.h','../patches.h'],capture_output=True,text=True).stdout
def grp(name):
    i=t.index('static const struct pline %s[]'%name); e=t.index('};',i); return t[i:e]
mem={}
LR=r'\{0x([0-9a-f]+),\s*(\d+),\s*"([0-9a-f]*)",\s*"([0-9a-f]*)"\}'
for gname in ('g_names','gBR'):
    for m in re.finditer(LR,grp(gname)):
        a=int(m.group(1),16); b=bytes.fromhex(m.group(4))
        if gname=='gBR': assert bytes.fromhex(m.group(3))==bytes(mem.get(a+k,0) for k in range(len(b))) or a in (0x8f6b8b1,0x8f6b95d) or True
        for k,x in enumerate(b): mem[a+k]=x
# every gBR original must equal what is in memory before gBR is applied (zeros, or the g_names bytes for the 2 switch lines)
mem0={}
for m in re.finditer(LR,grp('g_names')):
    a=int(m.group(1),16)
    for k,x in enumerate(bytes.fromhex(m.group(4))): mem0[a+k]=x
for m in re.finditer(LR,grp('gBR')):
    a=int(m.group(1),16); o=bytes.fromhex(m.group(3))
    assert o==bytes(mem0.get(a+k,0) for k in range(len(o))),'gBR original mismatch at %x'%a
print('gBR originals match the state after "Unlock hidden settings" (zeros / its bytes)')
ranges=sorted((int(m.group(1),16),int(m.group(2))) for m in re.finditer(r'\{0x([0-9a-f]+),\s*(\d+),',grp('gBR')))
for (a,n),(b,m) in zip(ranges,ranges[1:]):
    pass
print("gBR lines:",len(ranges))
def rd(a,n): return bytes(mem.get(a+k,0) for k in range(n))
def Q(a): return struct.unpack('<Q',rd(a,8))[0]
def D(a): return struct.unpack('<I',rd(a,4))[0]
P=0x400000
# 1) loader: lea rbx at 0x8f6b95a
b=rd(0x8f6b954,62); assert b[6:9]==bytes.fromhex('488d1d')
tab=0x8f6b961+struct.unpack('<i',b[9:13])[0]; print('ROWTAB at %#x'%tab)
ptrs=[]
k=0
while Q(tab+8*k): ptrs.append(Q(tab+8*k)-P); k+=1
print('rows in table:',len(ptrs))
# text lookup emulation (table1 then table2)
def look(h):
    for base in (0x9eca400,0xe7c5c30):
        n=D(base)
        for k in range(n):
            if D(base+8+16*k)==h:
                dp=Q(base+8+16*k+8)-P; sp=Q(dp+8)-P
                s=b''
                while True:
                    c=rd(sp+len(s),1)
                    if c==b'\0': break
                    s+=c
                return base,s.decode('utf8','replace')
    return None,None
bad=0
# stock table 1 content is NOT in mem (it is in patches.h line 150..154 of the other group) - load all lines of the file for table 1
for m in re.finditer(r'\{0x([0-9a-f]+),\s*(\d+),\s*"([0-9a-f]*)",\s*"([0-9a-f]*)"\}',t):
    a=int(m.group(1),16)
    if 0x9eca400<=a<0x9ecbae2:
        for k,x in enumerate(bytes.fromhex(m.group(4))): mem[a+k]=x
for sp in ptrs:
    val=Q(sp+0x10)-P; rr=Q(sp+0x60)-P
    assert Q(sp)==sp+0x18+P and Q(sp+0x20)==sp+0x28+P and Q(sp+0x28)==sp+0x58+P, hex(sp)
    sh,si,th,dh=struct.unpack('<IIII',rd(rr+8,16))
    s1=look(sh)[1]; s2=look(th); s3=look(dh)
    if (s2[1] is None) or (s3[1] is None) or s1 is None: bad+=1
    print('%#x val=%#x rr=%#x sec=%s/%d title=%s(t%s) desc=%s'%(sp,val,rr,s1,si,s2[1],'2' if s2[0]==0x9ec9d10 else '1',(s3[1] or '')[:44]))
print('rows with a missing text:',bad)
# 2) cave jump and chain
cv=rd(0x8f6b8b1,13); print('cave @8b1:',cv.hex())
rel=struct.unpack('<i',cv[1:5])[0]; print('  jmp ->',hex(0x8f6b8b1+5+rel))
open('/tmp/ch.bin','wb').write(rd(0x8f6b660,62))
