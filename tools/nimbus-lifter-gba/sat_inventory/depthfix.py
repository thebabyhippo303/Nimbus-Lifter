import sys, glob, hashlib, collections, bisect
G=sys.argv[1]; BD=sys.argv[2]; VDS=sys.argv[3:]
rom=open("/home/charles-ruble/Games/GBA/%s/intake/x/rom.gba"%G,"rb").read(); B=0x08000000
gaps={}
for l in open(BD+"/gaps.tsv"):
    if l.startswith("#"): continue
    f=l.rstrip("\n").split("\t")
    if f[0]=="8": gaps[f[1]]=(f[3],f[4])
raw={}
for vd in VDS:
    for fp in sorted(glob.glob(vd+"/video-*.bin")):
        v=open(fp,"rb").read()[:0x18000]
        for off in range(0,0x18000-63,32):
            b=v[off:off+64]; k=hashlib.sha1(b).hexdigest()
            if k in gaps and k not in raw: raw[k]=b
items=[]
for l in open(G+"/gfx_items_main.tsv"):
    f,base,a,n,cls,kind,note=l.rstrip("\n").split("\t")
    if kind=="tiles4" and f.endswith("rom.gba"): items.append((int(a,16),int(n),cls))
items.sort(); ks=[x[0] for x in items]
hit=collections.defaultdict(list)
for k,b in raw.items():
    i=rom.find(b)
    while i>=0:
        a=B+i; j=bisect.bisect_right(ks,a)-1
        if j>=0 and items[j][0]<=a<items[j][0]+items[j][1] and (a-items[j][0])%64==0:
            hit[items[j]].append((a,gaps[k])); break
        i=rom.find(b,i+1)
for it,v in sorted(hit.items()):
    print("%08x\t%d\t%s\t%d 8bpp tiles drawn 64-aligned in it; e.g. frame %s %s" % (it[0], it[1], it[2], len(v), v[0][1][0], v[0][1][1]))
