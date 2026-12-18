import sys, glob, hashlib, struct, collections, os
G=sys.argv[1]; BD=sys.argv[2]; VD=sys.argv[3]
rom=open("/home/charles-ruble/Games/GBA/%s/intake/x/rom.gba"%G,"rb").read(); B=0x08000000
gaps={}
for l in open(BD+"/gaps.tsv"):
    if l.startswith("#"): continue
    f=l.split("\t"); gaps[(int(f[0]),f[1])]=(f[3],f[4])
# recover raw bytes from the dumps
raw={}
OBJ={(0,0):(1,1),(0,1):(2,2),(0,2):(4,4),(0,3):(8,8),(1,0):(2,1),(1,1):(4,1),(1,2):(4,2),(1,3):(8,4),(2,0):(1,2),(2,1):(1,4),(2,2):(2,4),(2,3):(4,8)}
for fp in sorted(glob.glob(VD+"/video-*.bin")):
    v=open(fp,"rb").read(); vram=v[:0x18000]
    for dep in (4,8):
        sz=32 if dep==4 else 64
        for off in range(0,0x18000-sz+1,32):
            b=vram[off:off+sz]; k=(dep,hashlib.sha1(b).hexdigest())
            if k in gaps and k not in raw: raw[k]=b
    if len(raw)==len(gaps): break
segs=[l.rstrip("\n").split("\t") for l in open(G+"/final_regions.tsv") if not l.startswith("#")]
segs=[(int(a,16),int(n),c) for a,n,c in segs]
import bisect; keys=[s[0] for s in segs]
cls=collections.Counter(); ex=collections.defaultdict(list)
for k,b in raw.items():
    i=rom.find(b)
    if i<0: cls[("not in ROM as bytes", k[0], gaps[k][1])]+=1; continue
    j=bisect.bisect_right(keys,B+i)-1; c=segs[j][2]
    cls[("in ROM: "+c, k[0], gaps[k][1])]+=1; ex[("in ROM: "+c, k[0], gaps[k][1])].append("%08x"%(B+i))
for k,v in cls.most_common(): print(v, k, ex[k][:3])
print("recovered", len(raw), "of", len(gaps))
