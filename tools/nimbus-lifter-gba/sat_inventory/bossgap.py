B=0x08000000
us=open("/home/charles-ruble/Games/GBA/B3SE78/intake/x/rom.gba","rb").read(); eu=open("B3SE78/decomp/layout_image.gba","rb").read()
ges, gel, gus, gul = 0x080d58cc, 13372, 0x080d5544, 13368
rows=[l.rstrip("\n").split("\t") for l in open("B3SE78/decomp/classified.tsv")]
rows=[(int(a,16),int(n),c,s) for a,n,c,o,s,i in rows if ges<=int(a,16)<ges+gel]
use={}
for l in open("B3SE78/decomp/baserom_usage.tsv"):
    f=l.rstrip("\n").split("\t"); use[f[2]]=f[3]
out=[]; shift=0; stat={"match0":0,"match-4":0,"carried":0}
for a,n,c,s in rows:
    pat=eu[a-B:a-B+n]; zero=not any(pat)
    if not zero and n>=4:
        u0=us[gus+(a-ges)-B:gus+(a-ges)-B+n]; u4=us[gus+(a-ges)-4-B:gus+(a-ges)-4-B+n]
        if u0==pat: shift=0; stat["match0"]+=1
        elif u4==pat: shift=-4; stat["match-4"]+=1
        else: stat["carried"]+=1
    else: stat["carried"]+=1
    ua=gus+(a-ges)+shift
    k=use.get(s,"")
    cls=c if c not in ("undecoded-no-use","undecoded-other","undecoded-anim-info","direct-tiles?","direct-palettes?") else ("game-data" if k in ("anim-info","other","map","tiles") else c)
    out.append("%08x\t%d\t%s\t%s (EU %08x, shift %d, %s)\n"%(ua,n,cls,s,a,shift,k or "decompiled"))
open("B3SE78/bossgap_regions.tsv","w").write("".join(out)); print(stat, len(out))
