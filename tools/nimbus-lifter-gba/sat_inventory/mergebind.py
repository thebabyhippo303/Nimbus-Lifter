import struct
B=0x08000000; r=open("/home/charles-ruble/Games/GBA/ASOE78/intake/x/rom.gba","rb").read()
lit=[l for l in open("ASOE78/litbind.tsv") if not l.startswith("#")]
have=set(l.split("\t")[0] for l in lit)
add=[]; seen=set(); d8=[]
for l in open("ASOE78/gfxbind.tsv"):
    if l.startswith("#"): continue
    f=l.rstrip("\n").split("\t")
    if f[0] in have or f[0] in seen: continue
    seen.add(f[0]); add.append(l if l.endswith("\n") else l+"\n")
    if ":" in f[4]:
        ma,wh=f[4].split(":"); w,h=(int(v) for v in wh.split("x")); ma=int(ma,16); tn=int(f[1])
        v=struct.unpack_from("<%dH"%(w*h),r,ma-B)
        if set(e>>12 for e in v)=={0} and max(e&0x3ff for e in v)+1==tn//64: d8.append("%s\t%d\t8bpp by its map: indices 0..%d = bytes/64, no palette bits (%s)\n"%(f[0],tn,tn//64-1,f[5]))
open("ASOE78/codeloaded_bind.tsv","w").write("# tiles\tbytes\tpalette\tpalette_bytes\tmap\tevidence\n"+"".join(lit)+"".join(add))
ex=open("ASOE78/depth8_extra.tsv").read()
for x in d8:
    if x.split("\t")[0] not in ex: ex+=x
open("ASOE78/depth8_extra.tsv","w").write(ex)
print("bound rows", len(lit)+len(add), "(litbind", len(lit), "+ source struct", len(add), "); 8bpp by map test", len(d8))
