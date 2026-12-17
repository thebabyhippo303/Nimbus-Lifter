# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""One Gekko instruction table. Encodings: IBM 750CL User's Manual, appendix A.

Cycle/CFG policy is compatibility data from CF-1..4 in the redacted directive.
The table is shared by decoding, annotations, lowering, and control-flow analysis.
"""
from dataclasses import dataclass
from enum import Enum


@dataclass(frozen=True)
class Spec:
    name: str
    mask: int
    bits: int
    family: str
    cost: int = 1
    floating: bool = False
    transparent: bool = False
    outlinable: bool = False
    terminal: bool = False
    record: bool = False
    overflow: bool = False


_table = []


def add(primary, rows, family, *, bits=0, floating=False, transparent=False,
        outlinable=False, terminal=False, record=False, overflow=False):
    for row in rows.split():
        encoding, name, *cycle = row.split(":")
        xo = int(encoding)
        mask = 0xFC000000 | (((1 << bits) - 1) << 1)
        _table.append(Spec(name, mask, (primary << 26) | (xo << 1), family,
                           int(cycle[0]) if cycle else 1, floating, transparent,
                           outlinable or transparent, terminal, record, overflow))


for primary, name, family, cost in (
    (7,"mulli","immediate",3), (8,"subfic","immediate",1),
    (10,"cmpli","compare",1), (11,"cmpi","compare",1),
    (12,"addic","immediate",1), (13,"addic.","immediate",1),
    (14,"addi","immediate",1), (15,"addis","immediate",1),
    (20,"rlwimi","rotate",1), (21,"rlwinm","rotate",1), (23,"rlwnm","rotate",1),
    (24,"ori","logical_imm",1), (25,"oris","logical_imm",1),
    (26,"xori","logical_imm",1), (27,"xoris","logical_imm",1),
    (28,"andi.","logical_imm",1), (29,"andis.","logical_imm",1)):
    add(primary, f"0:{name}:{cost}", family, transparent=True, record=family=="rotate")
add(3, "0:twi", "trap")
add(16, "0:bc", "branch", terminal=True, transparent=True)
add(18, "0:b", "branch", terminal=True, transparent=True)
add(17, "0:sc:2", "system", terminal=True)
add(19, "16:bclr 528:bcctr", "branch", bits=10, terminal=True)
add(19, "50:rfi:2", "system", bits=10, terminal=True)
add(19, "150:isync", "system", bits=10)
add(19, "0:mcrf 33:crnor 129:crandc 193:crxor 225:crnand 257:crand 289:creqv 417:crorc 449:cror",
    "cr", bits=10, transparent=True)
add(31, "0:cmp 32:cmpl", "compare", bits=10, transparent=True)
add(31, "8:subfc 10:addc 40:subf 104:neg 136:subfe 138:adde 200:subfze 202:addze 232:subfme 234:addme 266:add",
    "arithmetic", bits=9, transparent=True, record=True, overflow=True)
add(31, "235:mullw:5 459:divwu:40 491:divw:40", "multiply", bits=9,
    transparent=True, record=True, overflow=True)
add(31, "11:mulhwu:5 75:mulhw:5", "multiply", bits=10, transparent=True, record=True)
add(31, "28:and 60:andc 124:nor 284:eqv 316:xor 412:orc 444:or 476:nand 26:cntlzw 922:extsh 954:extsb",
    "logical", bits=10, transparent=True, record=True)
add(31, "24:slw 536:srw 792:sraw 824:srawi", "shift", bits=10, transparent=True, record=True)
add(31, "19:mfcr 144:mtcrf", "cr", bits=10, transparent=True)
add(31, "512:mcrxr", "cr", bits=10)
for primary, name in enumerate("lwz lwzu lbz lbzu stw stwu stb stbu lhz lhzu lha lhau sth sthu lmw stmw".split(),32):
    add(primary, f"0:{name}:{11 if name in ('lmw','stmw') else 1}", "memory",
        outlinable=name not in ("lmw","stmw"))
add(31,"23:lwzx 55:lwzux 87:lbzx 119:lbzux 151:stwx 183:stwux 215:stbx 247:stbux 279:lhzx 311:lhzux 343:lhax 375:lhaux 407:sthx 439:sthux 534:lwbrx 662:stwbrx 790:lhbrx 918:sthbrx",
    "memory", bits=10, outlinable=True)
add(31,"20:lwarx 150:stwcx. 533:lswx 597:lswi 661:stswx 725:stswi", "memory_special", bits=10)
for primary, name in enumerate("lfs lfsu lfd lfdu stfs stfsu stfd stfdu".split(),48):
    add(primary,f"0:{name}","float_memory",floating=True)
add(31,"535:lfsx 567:lfsux 599:lfdx 631:lfdux 663:stfsx 695:stfsux 727:stfdx 759:stfdux 983:stfiwx",
    "float_memory",bits=10,floating=True)
for primary, name in ((56,"psq_l"),(57,"psq_lu"),(60,"psq_st"),(61,"psq_stu")):
    add(primary,f"0:{name}","quantized",floating=True)
add(4,"6:psq_lx 7:psq_stx 38:psq_lux 39:psq_stux","quantized",bits=6,floating=True)
add(31,"4:tw:2","trap",bits=10)
add(31,"54:dcbst:0 86:dcbf:0 470:dcbi:0 982:icbi:0","fallback",bits=10,terminal=True)
add(31,"83:mfmsr 146:mtmsr 210:mtsr 242:mtsrin 306:tlbie 310:eciwx 339:mfspr 371:mftb 438:ecowx 467:mtspr:2 566:tlbsync 598:sync:3 595:mfsr:3 659:mfsrin:3 854:eieio 1014:dcbz:5 246:dcbtst:2 278:dcbt:2",
    "system",bits=10)
add(4,"1014:dcbz_l","system",bits=10)
for primary, suffix in ((59,"s"),(63,"")):
    add(primary, f"18:fdiv{suffix}:{17 if suffix else 31} 20:fsub{suffix} 21:fadd{suffix} 25:fmul{suffix} 28:fmsub{suffix} 29:fmadd{suffix} 30:fnmsub{suffix} 31:fnmadd{suffix}",
        "float",bits=5,floating=True,record=True)
add(59,"24:fres","float",bits=5,floating=True,record=True)
add(63,"23:fsel 26:frsqrte","float",bits=5,floating=True,record=True)
add(63,"12:frsp 14:fctiw 15:fctiwz 40:fneg 72:fmr 136:fnabs 264:fabs","float",bits=10,floating=True,record=True)
add(63,"0:fcmpu 32:fcmpo","float_compare",bits=10,floating=True)
add(63,"38:mtfsb1:3 64:mcrfs 70:mtfsb0:3 134:mtfsfi:3 583:mffs 711:mtfsf:3","fpscr",bits=10,floating=True,record=True)
add(4,"10:ps_sum0 11:ps_sum1 12:ps_muls0 13:ps_muls1 14:ps_madds0 15:ps_madds1 18:ps_div:17 20:ps_sub 21:ps_add 23:ps_sel 24:ps_res 25:ps_mul 26:ps_rsqrte:2 28:ps_msub 29:ps_madd 30:ps_nmsub 31:ps_nmadd",
    "paired",bits=5,floating=True,record=True)
add(4,"40:ps_neg 72:ps_mr 136:ps_nabs 264:ps_abs 528:ps_merge00 560:ps_merge01 592:ps_merge10 624:ps_merge11",
    "paired",bits=10,floating=True,record=True)
add(4,"0:ps_cmpu0 32:ps_cmpo0 64:ps_cmpu1 96:ps_cmpo1","float_compare",bits=10,floating=True)

TABLE = tuple(sorted(_table, key=lambda s: (-s.mask.bit_count(), s.bits)))
Opcode = Enum("Opcode", {s.name.upper().replace(".","_DOT"): s.name for s in TABLE} | {"UNKNOWN":"unknown"})
UNKNOWN = Spec("unknown",0,0,"fallback",0,terminal=True)
BY_PRIMARY = {p: tuple(s for s in TABLE if s.bits >> 26 == p) for p in range(64)}
INLINE_SPRS = {1:"xer",8:"lr",9:"ctr",26:"srr0",27:"srr1",282:"ear",920:"hid2"} | {
    912+i: f"gqr[{i}]" for i in range(8)}


def signed(value, width):
    return (value & ((1 << width) - 1)) - ((value & (1 << (width - 1))) << 1)


@dataclass(frozen=True)
class Instruction:
    address: int
    word: int
    spec: Spec
    embedded: bool = False
    native_system: bool = False

    @property
    def name(self): return self.spec.name
    @property
    def d(self): return (self.word >> 21) & 31
    @property
    def a(self): return (self.word >> 16) & 31
    @property
    def b(self): return (self.word >> 11) & 31
    @property
    def c(self): return (self.word >> 6) & 31
    @property
    def crd(self): return (self.word >> 23) & 7
    @property
    def crs(self): return (self.word >> 18) & 7
    @property
    def spr(self): return self.a | (self.b << 5)
    @property
    def imm(self): return signed(self.word,16)
    @property
    def uimm(self): return self.word & 65535
    @property
    def rc(self): return self.spec.record and bool(self.word & 1)
    @property
    def oe(self): return self.spec.overflow and bool(self.word & 1024)
    @property
    def link(self): return self.spec.family == "branch" and bool(self.word & 1)
    @property
    def target(self):
        disp = signed(self.word & (0x03FFFFFC if self.name=="b" else 0xFFFC),26 if self.name=="b" else 16)
        return (disp + (0 if self.word & 2 else self.address)) & 0xFFFFFFFF
    @property
    def fallback(self):
        if self.native_system and self.name in ('mfspr','mtspr','dcbst','dcbf','dcbi','icbi'):
            return False
        return not self.embedded and (self.spec.family == "fallback" or
            (self.name in ("mfspr","mtspr") and self.spr not in INLINE_SPRS and
             not (self.name == "mfspr" and self.spr in (268,269))))
    @property
    def end_block(self): return self.spec.terminal and not self.embedded or self.fallback
    @property
    def cost(self): return 0 if self.embedded or self.fallback else self.spec.cost


def decode(word, address):
    if not 0 <= word <= 0xFFFFFFFF or not 0 <= address <= 0xFFFFFFFF or address & 3:
        raise ValueError("instruction word/address outside aligned u32 range")
    spec = next((s for s in BY_PRIMARY[word >> 26] if word & s.mask == s.bits),UNKNOWN)
    # Black-box AN-1 probe (2026-10-24): primary-opcode-zero words are data too,
    # in addition to printable/zero-byte strings. The brief omitted that case.
    embedded = spec is UNKNOWN and (word >> 26 == 0 or all(b == 0 or 32 <= b < 127 for b in word.to_bytes(4,"big")))
    return Instruction(address,word,spec,embedded)


def rotate_mask(begin, end):
    if not 0 <= begin < 32 or not 0 <= end < 32:
        raise ValueError("rotate mask field outside 0..31")
    left, right = 0xFFFFFFFF >> begin, (0xFFFFFFFF << (31-end)) & 0xFFFFFFFF
    return left & right if begin <= end else left | right
