import collections, sys
g, n = sys.argv[1], int(sys.argv[2]); B=0x08000000
dc=bytearray(n); cls=sorted(set(l.split("\t")[2] for l in open(g+"/decomp/classified.tsv"))); ci={c:i+1 for i,c in enumerate(cls)}
for l in open(g+"/decomp/classified.tsv"):
    f=l.split("\t"); a=int(f[0],16)-B; k=int(f[1]); dc[a:a+k]=bytes([ci[f[2]]])*k
agree=collections.Counter()
for l in open(g+"/walk2/regions.tsv"):
    if l.startswith("#"): continue
    f=l.rstrip("\n").split("\t"); a=int(f[0],16)-B; k=int(f[1])
    if not f[2].startswith(("bg","stage","tilemap")): continue
    for c,v in collections.Counter(dc[a:a+k]).items(): agree[(f[2], cls[c-1] if c else "-")]+=v
for k,v in sorted(agree.items()): print("%-22s -> %-24s %9d"%(k[0],k[1],v))
