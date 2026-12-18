import sys, collections
B=0x08000000
us=open("/home/charles-ruble/Games/GBA/B3SE78/intake/x/rom.gba","rb").read(); eu=open("B3SE78/decomp/layout_image.gba","rb").read()
eurows=[l.rstrip("\n").split("\t") for l in open("B3SE78/decomp/classified.tsv")]
eurows=[(int(r[0],16),int(r[1]),r[2],r[4]) for r in eurows]
GFX=("sprite","bg-","ui-","direct-tiles","direct-maps","direct-palettes","palettes","chao","singlepak","stage-metatile")
regs=[]   # (addr, bytes, class, label) in claim order
regs.append((B,0xC0,"cartridge-header","rom header"))
regs.append((B+0xC0,0x080ce0b0-B-0xC0,"code","EU .text equivalent; first rodata (timer digits, EU 080ce438) at 080ce0b0"))
for f in ("B3SE78/walk2/regions.tsv","B3SE78/m4a/ranges.tsv"):
    for l in open(f):
        if l.startswith("#"): continue
        x=l.rstrip("\n").split("\t"); regs.append((int(x[0],16),int(x[1]),x[2],f.split("/")[1]+" "+(x[3] if len(x)>3 else "")))
for l in open("B3SE78/palette_anims.tsv"):
    a,n,nm,what,f=l.rstrip("\n").split("\t"); regs.append((int(a,16),int(n),"stage-palette-animations",nm+" "+what+" ("+f+" descriptor)"))
for l in open("B3SE78/bytemap2/streams.tsv"):
    if l.startswith("#"): continue
    a,kd,dsz,sb,c,ref=l.rstrip("\n").split("\t"); a=int(a,16)
    if kd=="rl" and 0x082b96b8<=a<0x082b96b8+132860: regs.append((a,int(sb),"stage-entities","RL stream, refs "+ref[:40]+" (groups of 4 per act, as SA2 entities.c)"))
regs.append((0x08e7ee64,1577372,"padding","0xFF tail"))
for l in open("B3SE78/decomp/assets_found.tsv"):
    a,n,ext,sym,path,c=l.rstrip("\n").split("\t")
    k={"4bpp":"asset-tiles-4bpp","8bpp":"asset-tiles-8bpp","gbapal":"asset-palette","tilemap2":"asset-map","tilemap1":"asset-map-u8","coll":"stage-collision","bin":"asset-bin"}.get(ext,"asset-"+ext)
    regs.append((int(a,16),int(n),k,"decomp asset "+sym+" "+path))
flag=[]
for l in open("B3SE78/transfer.tsv"):
    f=l.rstrip("\n").split("\t"); a=int(f[0],16); n=int(f[1])
    if f[4] in ("anchor","gap-same-size"): regs.append((a,n,f[2],"EU "+f[3]+" ("+f[4]+")")); continue
    ea,el=f[4].split()[2].split("+"); ea=int(ea,16); el=int(el)
    sel=[r for r in eurows if ea<=r[0]<ea+el]
    lo=a-B; hi=lo+n; got=[]; un=[]
    for r in sel:
        pat=eu[r[0]-B:r[0]-B+r[1]]
        j=us.find(pat,lo,hi) if r[1]>=4 and len(set(pat))>1 else -1
        if j>=0: regs.append((B+j,r[1],r[2],"EU "+r[3]+" (matched in differing gap)")); got.append(r)
        else: un.append(r)
    cls=collections.Counter(r[2] for r in un)
    g=[c for c in cls if c.startswith(GFX)]
    lab="gap EU %08x+%d vs US %d: unmatched EU %s"%(ea,el,n,",".join(r[3] for r in un[:6]))
    regs.append((a,n,"gap:"+("+".join(sorted(cls)) or "none"),lab))
    if g: flag.append((f[0],n,g,[(r[3],r[1],r[2]) for r in un if r[2].startswith(GFX)][:8]))
with open("B3SE78/regions_all.tsv","w") as o:
    for a,n,c,lb in regs: o.write("%08x\t%d\t%s\n"%(a,n,c))
with open("B3SE78/labels.tsv","w") as o:
    for a,n,c,lb in sorted(regs): o.write("%08x\t%s\n"%(a,lb[:200]))
print("regions",len(regs))
for x in flag: print("GFX in unmatched gap:", x)
