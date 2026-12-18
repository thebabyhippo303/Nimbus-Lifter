import sys, collections
B=0x08000000
us=open("/home/charles-ruble/Games/GBA/ASOE78/intake/x/rom.gba","rb").read(); eu=open("/home/charles-ruble/Games/GBA/ASOP6W/intake/x/rom.gba","rb").read()
eurows=[l.rstrip("\n").split("\t") for l in open("ASOP6W/decomp/classified.tsv")]
eurows=[(int(r[0],16),int(r[1]),r[2],r[4]) for r in eurows]
GFX=("sprite","bg-","ui-","direct-tiles","direct-maps","direct-palettes","palettes","chao","singlepak","stage-metatile")
regs=[]   # (addr, bytes, class, label) in claim order
regs.append((B,0xC0,"cartridge-header","rom header"))
regs.append((B+0xC0,0x0809b378-B-0xC0,"code","EU .text equivalent; libc memset ends at 0809b378"))
for l in open("ASOE78/walk2/regions.tsv"):
    if l.startswith("#"): continue
    a,n,c,o=l.rstrip("\n").split("\t"); regs.append((int(a,16),int(n),c,"walker "+o))
regs += [(0x086c7bd0,512,"direct-palettes","US-only screen palette (loader 0806a6a8, struct for 08052878)"),
         (0x086c7dd0,2368,"direct-tiles-8bpp","US-only screen tiles: 37 x 8bpp (map max index 36)"),
         (0x086c8710,1280,"direct-maps","US-only screen map 32x20")]
regs.append((0x087f8f48,31,"build-info","RomBuildInfo string"))
regs.append((0x087f8f67,0x08800000-0x087f8f67,"padding","0xFF tail"))
regs.append((0x0809be78,114900,"chao-garden-program","Tiny Chao Garden LZ77 stream (138,752 B decoded), loaded by LoadTinyChaoGarden"))
# the Chao gap: the EU symbols before (136 B) and after (1,572 B) the EU stream keep their offsets from the stream ends
eu_chao=(0x0809c170,126420)
for r in eurows:
    if 0x0809c0e8<=r[0]<eu_chao[0]: regs.append((0x0809bdf0+(r[0]-0x0809c0e8),r[1],r[2],"EU "+r[3]+" (before the TCG stream)"))
    if eu_chao[0]+eu_chao[1]<=r[0]<0x0809c0e8+128128: regs.append((0x080b7f4c+(r[0]-eu_chao[0]-eu_chao[1]),r[1],r[2],"EU "+r[3]+" (after the TCG stream)"))
flag=[]
for l in open("ASOE78/transfer.tsv"):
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
with open("ASOE78/regions_all.tsv","w") as o:
    for a,n,c,lb in regs: o.write("%08x\t%d\t%s\n"%(a,n,c))
with open("ASOE78/labels.tsv","w") as o:
    for a,n,c,lb in sorted(regs): o.write("%08x\t%s\n"%(a,lb[:200]))
print("regions",len(regs))
for x in flag: print("GFX in unmatched gap:", x)
