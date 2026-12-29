# image.bin = the game's program as it lies in memory, from your own decrypted eboot of 01.003.001 (never part of this repository)
import struct,sys
s=open(sys.argv[1],"rb").read()
n=struct.unpack_from('<H',s,0x18)[0]; e=0x20+32*n
seg={(f>>20)&0xfff:o for f,o,c,u in (struct.unpack_from('<QQQQ',s,0x20+32*i) for i in range(n)) if f&0x800}
pho=struct.unpack_from('<Q',s,e+32)[0]; b=bytearray(0xe6e4000)
for i in range(struct.unpack_from('<H',s,e+56)[0]):
    t,fl,off,va,pa,fs,ms,al=struct.unpack_from('<IIQQQQQQ',s,e+pho+56*i)
    if t in(1,0x61000010) and fl: b[va:va+fs]=s[seg[i]:seg[i]+fs]
open('image.bin','wb').write(b)
