import struct,math,array
a=array.array('f'); a.frombytes(open('out.f32','rb').read())
# out: per block 256 L then 256 R
L=[];R=[]
for k in range(0,len(a),512): L+=a[k:k+256]; R+=a[k+256:k+512]
def g(x,f):
    c=2*math.cos(2*math.pi*f/48000); p=q=0.0
    for v in x: p,q=v+c*p-q,p
    return 2*math.sqrt(max(p*p+q*q-c*p*q,0))/len(x)
s=slice(48000*4,48000*5); l,r=L[s],R[s]
print('left  440 Hz %.4f, 1000 Hz %.4f | right 440 Hz %.4f, 1000 Hz %.4f'%(g(l,440),g(l,1000),g(r,440),g(r,1000)))
gaps=sum(1 for k in range(48000*3//256,len(L)//256) if not any(L[k*256:k*256+256]))
jump=max(abs(L[i]-L[i-1]) for i in range(48000*3,len(L)))
amp=max(map(abs,l)); print('silent blocks after 3 s:',gaps,'| biggest step %.4f, a clean 440 Hz tone at this level allows %.4f'%(jump,amp*2*math.pi*440/48000*1.05))
ok=g(l,440)>20*g(l,1000) and g(r,1000)>20*g(r,440) and gaps==0 and jump<amp*2*math.pi*440/48000*1.3
print('AUDIO','PASS' if ok else 'FAIL')
