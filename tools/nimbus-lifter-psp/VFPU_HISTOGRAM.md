# VFPU opcode histogram (ULUS10537)

Derived text only. Source: main `.text`-class executable sections of the decrypted EBOOT (base 0x08804040, plus the 456-word stub section at 0x08a663ec) and the 11 overlay executables (base 0x08a814a0) read from PACKFILE.BIN. "VFPU-slot word" means a 32-bit word whose major opcode (bits 31..26) is one of the Allegrex VFPU slots: 0x12, 0x18, 0x19, 0x1A, 0x1B, 0x32, 0x34, 0x35, 0x36, 0x37, 0x3A, 0x3C, 0x3D, 0x3E, 0x3F.

Totals: **20156 VFPU-slot words** (main 17553, overlays 2603); 1531 distinct words.

Main executable: 17553 / 17553 decoded (100.00%), 0 UNKNOWN-VFPU.

Overlays: 1281 decoded, 1322 UNKNOWN-VFPU (50.8% of overlay slot words undecoded). All 1322 are data inside executable sections: 1148 x 0xffffffff padding, ASCII text words, and one float constant. 119 of the 1281 overlay words that did decode are printable-ASCII/0xffffffff-like and are probably data too (see VFPU_EVIDENCE.md, notably vsge.s/vsbn.s which occur only there).

Overall: 18834 decoded / 20156 slot words = 93.44%; excluding data-looking words (1318 unknown + 119 decoded ASCII-like overlay words + 11 ASCII-like main words) the code coverage is 100% of what looks like code.


## By major opcode (bits 31..26)

| op | words | distinct | top decoded forms |
|---|---:|---:|---|
| 0x12 | 2021 | 62 | mfvc 1075, mtvc 891, UNKNOWN-VFPU 33, bvt 12, bvtl 8, bvfl 2 |
| 0x18 | 1279 | 143 | vsub.q 332, vadd.q 293, vadd.t 291, vsub.t 288, UNKNOWN-VFPU 26, vsbn.s 22 |
| 0x19 | 2109 | 124 | vdot.t 683, vscl.t 618, vmul.s 447, vscl.q 255, UNKNOWN-VFPU 44, vmul.q 38 |
| 0x1a | 39 | 12 | UNKNOWN-VFPU 39 |
| 0x1b | 586 | 97 | vcmp.s 332, vmin.t 52, vmax.t 52, vsge.s 39, UNKNOWN-VFPU 30, vmin.s 22 |
| 0x32 | 269 | 78 | lv.s 269 |
| 0x34 | 2867 | 199 | vcst.s 400, vzero.s 374, vrndi.s 359, vrsq.s 314, vcmovt.s 313, vsqrt.s 213 |
| 0x36 | 5228 | 340 | lv.q 5228 |
| 0x37 | 519 | 54 | vpfxd 321, vpfxs 93, vpfxt 59, vfim.s 37, viim.s 9 |
| 0x3a | 237 | 63 | sv.s 237 |
| 0x3c | 688 | 83 | vtfm4.q 224, vmidt.q 143, vmmul.q 87, vtfm3.t 86, vcrsp.t 71, vrot.q 52 |
| 0x3e | 3166 | 275 | sv.q 3166 |
| 0x3f | 1148 | 1 | UNKNOWN-VFPU 1148 |

## By major opcode and class bits (bits 25..21)

| op | bits25..21 | words | distinct | mnemonics |
|---|---:|---:|---:|---|
| 0x12 | 2 | 18 | 2 | UNKNOWN-VFPU 18 |
| 0x12 | 3 | 1075 | 14 | mfvc 1075 |
| 0x12 | 7 | 891 | 20 | mtvc 891 |
| 0x12 | 8 | 22 | 18 | bvt 12, bvtl 8, bvfl 2 |
| 0x12 | 10 | 9 | 5 | UNKNOWN-VFPU 9 |
| 0x12 | 12 | 1 | 1 | UNKNOWN-VFPU 1 |
| 0x12 | 26 | 5 | 2 | UNKNOWN-VFPU 5 |
| 0x18 | 0 | 591 | 65 | vadd.q 293, vadd.t 291, vadd.p 6, vadd.s 1 |
| 0x18 | 2 | 1 | 1 | vadd.s 1 |
| 0x18 | 3 | 1 | 1 | vadd.s 1 |
| 0x18 | 4 | 634 | 57 | vsub.q 332, vsub.t 288, vsub.p 12, vsub.s 2 |
| 0x18 | 5 | 2 | 2 | vsub.s 2 |
| 0x18 | 6 | 1 | 1 | vsub.s 1 |
| 0x18 | 10 | 9 | 3 | vsbn.s 9 |
| 0x18 | 11 | 13 | 5 | vsbn.s 13 |
| 0x18 | 18 | 3 | 2 | UNKNOWN-VFPU 3 |
| 0x18 | 19 | 9 | 1 | UNKNOWN-VFPU 9 |
| 0x18 | 26 | 10 | 2 | UNKNOWN-VFPU 10 |
| 0x18 | 27 | 4 | 2 | UNKNOWN-VFPU 4 |
| 0x18 | 30 | 1 | 1 | vdiv.s 1 |
| 0x19 | 0 | 53 | 25 | vmul.q 38, vmul.s 9, vmul.t 6 |
| 0x19 | 1 | 384 | 5 | vmul.s 384 |
| 0x19 | 2 | 5 | 3 | vmul.s 5 |
| 0x19 | 3 | 49 | 13 | vmul.s 49 |
| 0x19 | 4 | 690 | 20 | vdot.t 683, vdot.q 7 |
| 0x19 | 8 | 820 | 33 | vscl.t 564, vscl.q 250, vscl.p 6 |
| 0x19 | 9 | 5 | 4 | vscl.q 3, vscl.t 2 |
| 0x19 | 10 | 5 | 2 | vscl.p 4, vscl.q 1 |
| 0x19 | 11 | 93 | 15 | vscl.t 52, UNKNOWN-VFPU 40, vscl.q 1 |
| 0x19 | 12 | 1 | 1 | UNKNOWN-VFPU 1 |
| 0x19 | 16 | 1 | 1 | vhdp.q 1 |
| 0x19 | 27 | 3 | 2 | UNKNOWN-VFPU 3 |
| 0x1a | 3 | 14 | 3 | UNKNOWN-VFPU 14 |
| 0x1a | 11 | 22 | 7 | UNKNOWN-VFPU 22 |
| 0x1a | 27 | 3 | 2 | UNKNOWN-VFPU 3 |
| 0x1b | 0 | 323 | 13 | vcmp.s 318, vcmp.p 3, vcmp.t 2 |
| 0x1b | 1 | 6 | 1 | vcmp.s 6 |
| 0x1b | 2 | 14 | 7 | UNKNOWN-VFPU 8, vcmp.s 6 |
| 0x1b | 3 | 16 | 5 | UNKNOWN-VFPU 14, vcmp.s 2 |
| 0x1b | 8 | 81 | 25 | vmin.t 52, vmin.q 15, vmin.p 12, vmin.s 2 |
| 0x1b | 9 | 2 | 2 | vmin.s 2 |
| 0x1b | 10 | 9 | 4 | vmin.s 9 |
| 0x1b | 11 | 9 | 5 | vmin.s 9 |
| 0x1b | 12 | 79 | 23 | vmax.t 52, vmax.q 15, vmax.p 12 |
| 0x1b | 19 | 8 | 5 | UNKNOWN-VFPU 8 |
| 0x1b | 27 | 39 | 7 | vsge.s 39 |
| 0x32 | 4 | 126 | 14 | lv.s 126 |
| 0x32 | 5 | 27 | 14 | lv.s 27 |
| 0x32 | 6 | 5 | 5 | lv.s 5 |
| 0x32 | 7 | 8 | 8 | lv.s 8 |
| 0x32 | 8 | 1 | 1 | lv.s 1 |
| 0x32 | 9 | 1 | 1 | lv.s 1 |
| 0x32 | 10 | 1 | 1 | lv.s 1 |
| 0x32 | 16 | 18 | 9 | lv.s 18 |
| 0x32 | 17 | 6 | 6 | lv.s 6 |
| 0x32 | 18 | 42 | 6 | lv.s 42 |
| 0x32 | 21 | 12 | 6 | lv.s 12 |
| 0x32 | 29 | 22 | 7 | lv.s 22 |
| 0x34 | 0 | 1578 | 103 | vzero.s 374, vrsq.s 314, vsqrt.s 213, vsin.s 202, vcos.s 182, vidt.q 62, vrcp.s 55, vmov.q 45 |
| 0x34 | 1 | 400 | 26 | vrndi.s 359, vs2i.p 16, vi2s.q 16, vi2uc.q 6, vuc2ifs.s 2, vrndf1.s 1 |
| 0x34 | 2 | 38 | 23 | vocp.s 20, vt5650.q 8, vsgn.s 7, vsgn.p 2, vsocp.s 1 |
| 0x34 | 3 | 400 | 10 | vcst.s 400 |
| 0x34 | 17 | 114 | 21 | vf2iz.q 58, vf2iz.p 56 |
| 0x34 | 20 | 20 | 10 | vi2f.q 18, vi2f.s 1, vi2f.t 1 |
| 0x34 | 21 | 317 | 6 | vcmovt.s 313, vcmovt.q 2, vcmovf.s 2 |
| 0x36 | 2 | 49 | 13 | lv.q 49 |
| 0x36 | 3 | 17 | 7 | lv.q 17 |
| 0x36 | 4 | 1024 | 34 | lv.q 1024 |
| 0x36 | 5 | 829 | 33 | lv.q 829 |
| 0x36 | 6 | 394 | 14 | lv.q 394 |
| 0x36 | 7 | 233 | 33 | lv.q 233 |
| 0x36 | 8 | 215 | 15 | lv.q 215 |
| 0x36 | 9 | 107 | 9 | lv.q 107 |
| 0x36 | 10 | 57 | 9 | lv.q 57 |
| 0x36 | 11 | 39 | 8 | lv.q 39 |
| 0x36 | 12 | 11 | 3 | lv.q 11 |
| 0x36 | 13 | 5 | 3 | lv.q 5 |
| 0x36 | 14 | 4 | 3 | lv.q 4 |
| 0x36 | 15 | 9 | 3 | lv.q 9 |
| 0x36 | 16 | 293 | 16 | lv.q 293 |
| 0x36 | 17 | 242 | 18 | lv.q 242 |
| 0x36 | 18 | 202 | 15 | lv.q 202 |
| 0x36 | 19 | 206 | 13 | lv.q 206 |
| 0x36 | 20 | 149 | 11 | lv.q 149 |
| 0x36 | 21 | 104 | 10 | lv.q 104 |
| 0x36 | 22 | 132 | 11 | lv.q 132 |
| 0x36 | 23 | 97 | 12 | lv.q 97 |
| 0x36 | 24 | 11 | 6 | lv.q 11 |
| 0x36 | 25 | 12 | 5 | lv.q 12 |
| 0x36 | 29 | 696 | 23 | lv.q 696 |
| 0x36 | 30 | 90 | 12 | lv.q 90 |
| 0x36 | 31 | 1 | 1 | lv.q 1 |
| 0x37 | 0 | 93 | 24 | vpfxs 93 |
| 0x37 | 8 | 59 | 7 | vpfxt 59 |
| 0x37 | 16 | 321 | 5 | vpfxd 321 |
| 0x37 | 24 | 4 | 4 | viim.s 4 |
| 0x37 | 25 | 3 | 3 | viim.s 3 |
| 0x37 | 26 | 2 | 2 | viim.s 2 |
| 0x37 | 28 | 9 | 5 | vfim.s 9 |
| 0x37 | 30 | 2 | 1 | vfim.s 2 |
| 0x37 | 31 | 26 | 3 | vfim.s 26 |
| 0x3a | 4 | 117 | 16 | sv.s 117 |
| 0x3a | 5 | 29 | 6 | sv.s 29 |
| 0x3a | 6 | 1 | 1 | sv.s 1 |
| 0x3a | 7 | 1 | 1 | sv.s 1 |
| 0x3a | 12 | 2 | 2 | sv.s 2 |
| 0x3a | 16 | 19 | 13 | sv.s 19 |
| 0x3a | 17 | 6 | 6 | sv.s 6 |
| 0x3a | 18 | 36 | 6 | sv.s 36 |
| 0x3a | 21 | 12 | 6 | sv.s 12 |
| 0x3a | 29 | 14 | 6 | sv.s 14 |
| 0x3c | 1 | 87 | 13 | vmmul.q 87 |
| 0x3c | 8 | 86 | 10 | vtfm3.t 86 |
| 0x3c | 12 | 224 | 33 | vtfm4.q 224 |
| 0x3c | 20 | 88 | 7 | vcrsp.t 71, vqmul.q 17 |
| 0x3c | 28 | 150 | 5 | vmidt.q 143, vmmov.q 5, UNKNOWN-VFPU 2 |
| 0x3c | 29 | 53 | 15 | vrot.q 52, vrot.p 1 |
| 0x3e | 2 | 21 | 6 | sv.q 21 |
| 0x3e | 3 | 8 | 3 | sv.q 8 |
| 0x3e | 4 | 842 | 42 | sv.q 842 |
| 0x3e | 5 | 305 | 29 | sv.q 305 |
| 0x3e | 6 | 263 | 18 | sv.q 263 |
| 0x3e | 7 | 119 | 13 | sv.q 119 |
| 0x3e | 8 | 93 | 8 | sv.q 93 |
| 0x3e | 9 | 49 | 6 | sv.q 49 |
| 0x3e | 10 | 28 | 3 | sv.q 28 |
| 0x3e | 11 | 15 | 3 | sv.q 15 |
| 0x3e | 12 | 6 | 2 | sv.q 6 |
| 0x3e | 13 | 7 | 3 | sv.q 7 |
| 0x3e | 14 | 5 | 4 | sv.q 5 |
| 0x3e | 15 | 5 | 3 | sv.q 5 |
| 0x3e | 16 | 125 | 11 | sv.q 125 |
| 0x3e | 17 | 174 | 21 | sv.q 174 |
| 0x3e | 18 | 112 | 15 | sv.q 112 |
| 0x3e | 19 | 111 | 7 | sv.q 111 |
| 0x3e | 20 | 80 | 15 | sv.q 80 |
| 0x3e | 21 | 57 | 7 | sv.q 57 |
| 0x3e | 22 | 89 | 10 | sv.q 89 |
| 0x3e | 23 | 72 | 14 | sv.q 72 |
| 0x3e | 24 | 5 | 2 | sv.q 5 |
| 0x3e | 25 | 5 | 3 | sv.q 5 |
| 0x3e | 29 | 512 | 16 | sv.q 512 |
| 0x3e | 30 | 55 | 9 | sv.q 55 |
| 0x3e | 31 | 3 | 2 | sv.q 3 |
| 0x3f | 31 | 1148 | 1 | UNKNOWN-VFPU 1148 |

## Decoded mnemonics (all scopes)

`runs` = occurrences with at least two other VFPU instructions within +-2 words (evidence the word is code).

| mnemonic | count | runs | first pc | example |
|---|---:|---:|---|---|
| lv.q | 5228 | 4982 | 0x08805c5c | `lv.q C400, 0($21)` |
| sv.q | 3166 | 3138 | 0x08805c4c | `sv.q C000, 0($4)` |
| mfvc | 1075 | 719 | 0x088056d4 | `mfvc $12, $0` |
| mtvc | 891 | 825 | 0x088056c4 | `mtvc $12, $0` |
| vdot.t | 683 | 682 | 0x0880a300 | `vdot.t S010, C000, C000` |
| vscl.t | 618 | 617 | 0x08805c80 | `vscl.t C400, C400, S410` |
| vmul.s | 447 | 407 | 0x088056cc | `vmul.s S000, S000, S001` |
| vcst.s | 400 | 400 | 0x088056c8 | `vcst.s S001, 5` |
| vzero.s | 374 | 374 | 0x0880a304 | `vzero.s S011` |
| vrndi.s | 359 | 17 | 0x08882b34 | `vrndi.s S000` |
| vcmp.s | 332 | 332 | 0x0880a308 | `vcmp.s cond8, S010, S000` |
| vsub.q | 332 | 332 | 0x0880a36c | `vsub.q C000, C000, C010` |
| vpfxd | 321 | 321 | 0x0880a314 | `vpfxd 0x83f` |
| vrsq.s | 314 | 314 | 0x0880a30c | `vrsq.s S010, S010` |
| vcmovt.s | 313 | 313 | 0x0880a310 | `vcmovt.s S010, S011, 0` |
| vadd.q | 293 | 293 | 0x088109b0 | `vadd.q C010, C010, C000` |
| vadd.t | 291 | 287 | 0x0880e268 | `vadd.t C200, C000, C100` |
| vsub.t | 288 | 288 | 0x0880e26c | `vsub.t C300, C100, C000` |
| lv.s | 269 | 262 | 0x0880e244 | `lv.s S000, 0($16)` |
| vscl.q | 255 | 255 | 0x0880e378 | `vscl.q C000, C000, S100` |
| sv.s | 237 | 208 | 0x0880e2f8 | `sv.s S000, 0($16)` |
| vtfm4.q | 224 | 205 | 0x0880aec0 | `vtfm4.q C000, E100, C200` |
| vsqrt.s | 213 | 213 | 0x0880a37c | `vsqrt.s S100, S100` |
| vsin.s | 202 | 202 | 0x088056d0 | `vsin.s S000, S000` |
| vcos.s | 182 | 182 | 0x0880f2c8 | `vcos.s S200, S000` |
| vmidt.q | 143 | 122 | 0x08805c48 | `vmidt.q E000` |
| vpfxs | 93 | 92 | 0x0880f2f0 | `vpfxs 0x1e4` |
| vmmul.q | 87 | 87 | 0x08805cac | `vmmul.q E400, M000, E100` |
| vtfm3.t | 86 | 86 | 0x0880a2d4 | `vtfm3.t C010, M100, C000` |
| vcrsp.t | 71 | 71 | 0x0880a358 | `vcrsp.t C000, C010, C020` |
| vidt.q | 62 | 62 | 0x08805c78 | `vidt.q C120` |
| vpfxt | 59 | 59 | 0x0880f4cc | `vpfxt 0x10e7` |
| vf2iz.q | 58 | 57 | 0x0880aecc | `vf2iz.q C200, C000, 0` |
| vf2iz.p | 56 | 56 | 0x08810b08 | `vf2iz.p C010, C000, 4` |
| vrcp.s | 55 | 55 | 0x0880aec4 | `vrcp.s S203, S003` |
| vrot.q | 52 | 52 | 0x08805c94 | `vrot.q C100, S402, 4` |
| vmin.t | 52 | 49 | 0x08860068 | `vmin.t C000, C000, C200` |
| vmax.t | 52 | 49 | 0x0886006c | `vmax.t C100, C100, C200` |
| vmov.q | 45 | 45 | 0x0888145c | `vmov.q C210, C200` |
| vneg.t | 43 | 42 | 0x0880a2e0 | `vneg.t C000, C010` |
| vzero.t | 40 | 40 | 0x0880a2d0 | `vzero.t C130` |
| vsge.s | 39 | 0 | 0x08a8e8f4 | `vsge.s S513, S503, S503` |
| vmul.q | 38 | 35 | 0x0882001c | `vmul.q C000, C000, C010` |
| vfim.s | 37 | 36 | 0x0880e25c | `vfim.s S003, 14336` |
| vone.s | 24 | 22 | 0x0880f3b0 | `vone.s S002` |
| vmin.s | 22 | 11 | 0x088b60e4 | `vmin.s S610, S610, S200` |
| vsbn.s | 22 | 0 | 0x08a8e8ec | `vsbn.s S732, S433, S503` |
| vocp.s | 20 | 20 | 0x0880f30c | `vocp.s S003, S003` |
| vi2f.q | 18 | 18 | 0x0883b81c | `vi2f.q C100, C100, 31` |
| vqmul.q | 17 | 16 | 0x08919460 | `vqmul.q C000, C010, C020` |
| vs2i.p | 16 | 16 | 0x0883b7fc | `vs2i.p C100, C000` |
| vi2s.q | 16 | 16 | 0x0883b880 | `vi2s.q C000, C100` |
| vmax.q | 15 | 15 | 0x088c154c | `vmax.q C000, C000, C010` |
| vmin.q | 15 | 15 | 0x088c1554 | `vmin.q C000, C000, C010` |
| vasin.s | 12 | 12 | 0x0880f304 | `vasin.s S000, S000` |
| bvt | 12 | 12 | 0x0880f3ac | `bvt 0, 0x880f408` |
| vsub.p | 12 | 12 | 0x0881d270 | `vsub.p C000, C020, C010` |
| vmin.p | 12 | 12 | 0x0882791c | `vmin.p C000, C100, C110` |
| vmax.p | 12 | 12 | 0x08827920 | `vmax.p C010, C100, C110` |
| vscl.p | 10 | 10 | 0x0881d274 | `vscl.p C000, C000, S030` |
| viim.s | 9 | 9 | 0x08881230 | `viim.s S300, 1808` |
| bvtl | 8 | 8 | 0x0880f300 | `bvtl 0, 0x880f320` |
| vt5650.q | 8 | 8 | 0x089bb904 | `vt5650.q C200, C000` |
| vsgn.s | 7 | 7 | 0x0880f2fc | `vsgn.s S001, S000` |
| vzero.q | 7 | 6 | 0x08934e58 | `vzero.q C010` |
| vdot.q | 7 | 7 | 0x089b0d00 | `vdot.q S000, C010, C020` |
| vadd.p | 6 | 6 | 0x0881d278 | `vadd.p C000, C010, C000` |
| vi2uc.q | 6 | 5 | 0x0882e9e4 | `vi2uc.q S100, R000` |
| vmul.t | 6 | 6 | 0x088b603c | `vmul.t C600, C500, C000` |
| vmmov.q | 5 | 4 | 0x0880ca2c | `vmmov.q E600, E200` |
| vsub.s | 5 | 5 | 0x0880f500 | `vsub.s S010, S010, S001` |
| vadd.s | 3 | 3 | 0x0880f3bc | `vadd.s S003, S001, S002` |
| vcmp.p | 3 | 3 | 0x0880f434 | `vcmp.p cond11, C000, C000` |
| bvfl | 2 | 2 | 0x0880f3c4 | `bvfl 0, 0x880f3dc` |
| vsgn.p | 2 | 2 | 0x0880f4f8 | `vsgn.p C000, C000` |
| vuc2ifs.s | 2 | 2 | 0x088eaf84 | `vuc2ifs.s C100, S000` |
| vsin.t | 2 | 2 | 0x089b0d5c | `vsin.t C030, C030` |
| vcmovt.q | 2 | 2 | 0x089b0d64 | `vcmovt.q C020, C020, 0` |
| vcmp.t | 2 | 2 | 0x089b2a40 | `vcmp.t cond1, C000, C010` |
| vcmovf.s | 2 | 2 | 0x089b2a48 | `vcmovf.s S200, S300, 5` |
| vrot.p | 1 | 1 | 0x0880f294 | `vrot.p C002, S000, 4` |
| vdiv.s | 1 | 1 | 0x0880f298 | `vdiv.s S000, S003, S002` |
| vsocp.s | 1 | 1 | 0x0880f3e8 | `vsocp.s C012, S003` |
| vmov.s | 1 | 1 | 0x0880f468 | `vmov.s S010, S003` |
| vi2f.s | 1 | 1 | 0x0880f4c8 | `vi2f.s S000, S000, 0` |
| vlog2.s | 1 | 1 | 0x0880f73c | `vlog2.s S000, S000` |
| vexp2.s | 1 | 1 | 0x0880f744 | `vexp2.s S000, S000` |
| vhdp.q | 1 | 0 | 0x08810824 | `vhdp.q S100, C010, C000` |
| vrndf1.s | 1 | 1 | 0x088b0afc | `vrndf1.s S000` |
| vi2f.t | 1 | 1 | 0x089c29c8 | `vi2f.t C000, C000, 0` |

## UNKNOWN-VFPU words (see VFPU_GAPS.tsv)

53 distinct words, 1322 occurrences, all in overlay data. Top by count:

- 0xffffffff x1148 (first at 0x08a83808, ov53b000)
- 0x48545f41 x14 (first at 0x08aa5f54, oved9800)
- 0x65726f63 x12 (first at 0x08aa77a0, oved9800)
- 0x68745f61 x12 (first at 0x08aec87c, ov1a8fc800)
- 0x69656d75 x11 (first at 0x08a847f4, ov5e4800)
- 0x656d7573 x11 (first at 0x08a84824, ov5e4800)
- 0x626d756e x9 (first at 0x08a8e69c, ov2fb1000)
- 0x635f3037 x8 (first at 0x08aa775c, oved9800)
- 0x6c6c6168 x8 (first at 0x08aa7760, oved9800)
- 0x65676e65 x8 (first at 0x08aa7764, oved9800)
- 0x6c5f6669 x6 (first at 0x08aec978, ov1a8fc800)
- 0x4952545f x4 (first at 0x08aa6010, oved9800)
