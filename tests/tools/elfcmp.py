# Compare pairs of object files (ours, GNU as): section bytes, relocations and symbols.
import struct,sys
def load(p):
    d=open(p,'rb').read(); so,=struct.unpack_from('<Q',d,40); n,sn=struct.unpack_from('<HH',d,60)
    H=[struct.unpack_from('<IIQQQQIIQQ',d,so+64*i) for i in range(n)]
    st=lambda o,a: d[o+a:d.index(b'\0',o+a)].decode()
    nm=[st(H[sn][4],h[0]) for h in H]; sec={}; rel={}; sy={}; syms=[]
    for i,h in enumerate(H):
        if h[1]==2:
            for o in range(h[4],h[4]+h[5],24):
                a,inf,oth,sh,v,s=struct.unpack_from('<IBBHQQ',d,o); name=st(H[h[6]][4],a); syms.append((name,inf,sh,v,s))
                if inf&15!=3 and name: sy[name]=(inf,oth,nm[sh] if sh<n else sh,v,s)
    for i,h in enumerate(H):
        if h[2]&2 or (h[1]==1 and h[5]): sec[nm[i]]=(h[1],h[2],h[5],h[8],b'' if h[1]==8 else d[h[4]:h[4]+h[5]])
        if h[1]==4:
            r=[]
            for o in range(h[4],h[4]+h[5],24):
                a,inf,ad=struct.unpack_from('<QQq',d,o); s=syms[inf>>32]; nme=nm[s[2]] if s[1]&15==3 else s[0]
                if s[1]>>4==0 and s[1]&15!=3: nme=nm[s[2]]; ad+=s[3]
                r.append((a,inf&0xffffffff,nme,ad))
            rel[nm[i]]=sorted(r)
    return {k:v for k,v in sec.items() if v[2] or 0},rel,sy
bad=0
for i in range(1,len(sys.argv),2):
    A,B=load(sys.argv[i]),load(sys.argv[i+1]); m=[]
    for k in set(A[0])|set(B[0]):
        x,y=A[0].get(k),B[0].get(k)
        if x!=y:
            if x and y and x[4]!=y[4]: j=next((j for j in range(min(len(x[4]),len(y[4]))) if x[4][j]!=y[4][j]),-1); m.append('%s differs at %#x (%d/%d): %s / %s'%(k,j,x[2],y[2],x[4][j-4:j+10].hex(),y[4][j-4:j+10].hex()))
            else: m.append('%s header %s / %s'%(k,x and x[:4],y and y[:4]))
    if A[1]!=B[1]: 
        for k in set(A[1])|set(B[1]):
            a,b=set(A[1].get(k,[])),set(B[1].get(k,[])); 
            if a!=b: m.append('%s only ours %s only gnu %s'%(k,sorted(a-b)[:3],sorted(b-a)[:3]))
    if A[2]!=B[2]: m.append('syms ours %s gnu %s'%(sorted(set(A[2].items())-set(B[2].items()))[:3],sorted(set(B[2].items())-set(A[2].items()))[:3]))
    if m: bad+=1; print(sys.argv[i].split('/')[-1],*m[:4],sep='\n   ') if bad<9 else 0
print(len(sys.argv)//2,'files,',bad,'differ')
sys.exit(bad != 0)
