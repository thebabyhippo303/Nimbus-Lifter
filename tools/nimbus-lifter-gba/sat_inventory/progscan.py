import sys, struct, collections, hashlib
sys.path.insert(0, "tools"); import agb_sat_inventory as q
def scan(name, d, base):
    n = len(d); words = [(base + o, struct.unpack_from("<I", d, o)[0]) for o in range(0, n - 3, 4)]
    vram = [(a, v) for a, v in words if 0x05000000 <= v < 0x05000400 or 0x06000000 <= v < 0x06018000]
    ptrs = [(a, v) for a, v in words if base <= v < base + n]
    lz = []
    for a, v in ptrs:
        o = v - base
        if o + 4 <= n and d[o] == 0x10:
            try:
                dd, ln = q.lz77_decode(d, o)
                if len(dd) >= 32: lz.append((v, ln, len(dd)))
            except Exception: pass
    lz = sorted(set(lz))
    print("==", name, n, "bytes, sha1", hashlib.sha1(d).hexdigest()[:12])
    print("  VRAM/PAL literal words:", len(vram), " ".join("%08x=%08x" % x for x in vram[:40]))
    print("  LZ77 streams pointed at:", len(lz), " ".join("%08x(%d->%d)" % x for x in lz[:30]))
    img = q.Rom(data=d, base=base)
    print("  sprite-table candidates:", q.find_sprite_tables(img, 2))
cart = q.Rom("/home/charles-ruble/Games/GBA/A2NE78/intake/x/rom.gba")
d, _ = q.lz77_decode(cart.b, 0x08cbac04 - q.B); scan("collect-rings client", d, 0x02000000)
b = cart.b[0x08cd0728 - q.B:]; d, ln = q.lz77_decode(cart.b, 0x08cd0728 - q.B); print("subgame_loader lz stream", ln); scan("subgame loader (gUnknown_08CD0728)", d, 0x02000000)
d = cart.b[0x08cd3704 - q.B - 0: 0x08cd3704 - q.B + 12620]
