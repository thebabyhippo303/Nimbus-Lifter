import struct, re
B=0x08000000; r=open("/home/charles-ruble/Games/GBA/B3SE78/intake/x/rom.gba","rb").read()
code=[struct.unpack_from("<I",r,o)[0] for o in range(0,0x080ce0b0-B,4)]
from collections import Counter; cc=Counter(code)
ges, gus = 0x080d58cc, 0x080d5544
want=[("gUnknown_080D66D8",0x080d66d8,128),("gOptionsBgPalette",None,512),("gUnknown_080D737C",0x080d737c,32),("gUnknown_080D739C",0x080d739c,32),("gUnknown_080D8A8C",0x080d8a8c,32)]
eu={}
for l in open("B3SE78/decomp/classified.tsv"):
    f=l.split("\t"); eu[f[4]]=int(f[0],16)
out=[]
for nm,ea,n in want:
    ea=eu.get(nm,ea)
    for d in (-4,0,-8,4,-2,2,-6,6):
        ua=gus+(ea-ges)+d
        if cc.get(ua):
            out.append((ua,n,nm,cc[ua],d)); break
    else: print("not found", nm, "%08x"%ea)
for ua,n,nm,c,d in out: print("%08x\t%d\tcode-loaded-palettes\t%s: decomp palette use; %d code literal(s) point here (EU %+d)"%(ua,n,nm,c,d))
