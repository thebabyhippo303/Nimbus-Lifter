#!/usr/bin/env python3
"""
r5900.py (MASTER-TOOL-MIRROR/tools/ps2recomp, Nimbus 1.8 lane CORE; moved from PS2 REVERSE ENGINEERING/tools/r5900_decoder.py) — Clean-Room PS2 Emotion Engine (R5900 + MMI + COP0/1/2 VU0 Macro) Decoder.

Provenance:
  Derived strictly from Apache-2.0 SLEIGH specifications in
  `repos/ghidra-emotionengine-reloaded/data/languages/{mips,eecore,cop0,cop1,cop2,vuupper}.sinc`
  and hardware facts in `repos/ps2tek/index.html`. Zero GPL code read or used.

Modelled on `tools/nimbus-lifter-psp/allegrex.py` so the PS2 lifter
(`MASTER-TOOL-MIRROR/tools/ps2recomp/`) can drop it in directly.
"""

from dataclasses import dataclass
import struct
from typing import List, Optional

GPR_NAMES = [
    "$zero", "$at", "$v0", "$v1", "$a0", "$a1", "$a2", "$a3",
    "$t0", "$t1", "$t2", "$t3", "$t4", "$t5", "$t6", "$t7",
    "$s0", "$s1", "$s2", "$s3", "$s4", "$s5", "$s6", "$s7",
    "$t8", "$t9", "$k0", "$k1", "$gp", "$sp", "$fp", "$ra",
]

XYZW = "xyzw"


def dest_mask_str(d: int) -> str:
    return "".join(c for i, c in enumerate(XYZW) if (d >> (3 - i)) & 1)


@dataclass
class R5900Insn:
    word: int
    pc: int
    mnemonic: str
    kind: str  # alu | alu64 | mmi | branch | jump | mem | mem128 | fpu | vu0 | cop0 | syscall | trap | nop | unknown
    rs: int = 0
    rt: int = 0
    rd: int = 0
    sa: int = 0
    imm: int = 0
    target: int = 0
    dest_mask: int = 0
    bc: int = 0
    delay_slot: bool = False
    likely: bool = False
    is_call: bool = False
    is_return: bool = False
    is_indirect: bool = False
    text: str = ""


# SPECIAL (opcode 0x00) function table
SPECIAL_OPS = {
    0x00: ("sll", "alu"),
    0x02: ("srl", "alu"),
    0x03: ("sra", "alu"),
    0x04: ("sllv", "alu"),
    0x06: ("srlv", "alu"),
    0x07: ("srav", "alu"),
    0x08: ("jr", "jump"),
    0x09: ("jalr", "jump"),
    0x0A: ("movz", "alu64"),
    0x0B: ("movn", "alu64"),
    0x0C: ("syscall", "syscall"),
    0x0D: ("break", "trap"),
    0x0F: ("sync", "nop"),
    0x10: ("mfhi", "alu64"),
    0x11: ("mthi", "alu64"),
    0x12: ("mflo", "alu64"),
    0x13: ("mtlo", "alu64"),
    0x14: ("dsllv", "alu64"),
    0x16: ("dsrlv", "alu64"),
    0x17: ("dsrav", "alu64"),
    0x18: ("mult", "alu"),
    0x19: ("multu", "alu"),
    0x1A: ("div", "alu"),
    0x1B: ("divu", "alu"),
    0x20: ("add", "alu"),
    0x21: ("addu", "alu"),
    0x22: ("sub", "alu"),
    0x23: ("subu", "alu"),
    0x24: ("and", "alu64"),
    0x25: ("or", "alu64"),
    0x26: ("xor", "alu64"),
    0x27: ("nor", "alu64"),
    0x28: ("mfsa", "alu64"),
    0x29: ("mtsa", "alu64"),
    0x2A: ("slt", "alu64"),
    0x2B: ("sltu", "alu64"),
    0x2C: ("dadd", "alu64"),
    0x2D: ("daddu", "alu64"),
    0x2E: ("dsub", "alu64"),
    0x2F: ("dsubu", "alu64"),
    0x30: ("tge", "trap"),
    0x31: ("tgeu", "trap"),
    0x32: ("tlt", "trap"),
    0x33: ("tltu", "trap"),
    0x34: ("teq", "trap"),
    0x36: ("tne", "trap"),
    0x38: ("dsll", "alu64"),
    0x3A: ("dsrl", "alu64"),
    0x3B: ("dsra", "alu64"),
    0x3C: ("dsll32", "alu64"),
    0x3E: ("dsrl32", "alu64"),
    0x3F: ("dsra32", "alu64"),
}

# REGIMM (opcode 0x01) rt field
REGIMM_OPS = {
    0x00: ("bltz", "branch", False, False),
    0x01: ("bgez", "branch", False, False),
    0x02: ("bltzl", "branch", True, False),
    0x03: ("bgezl", "branch", True, False),
    0x08: ("tgei", "trap", False, False),
    0x09: ("tgeiu", "trap", False, False),
    0x0A: ("tlti", "trap", False, False),
    0x0B: ("tltiu", "trap", False, False),
    0x0C: ("teqi", "trap", False, False),
    0x0E: ("tnei", "trap", False, False),
    0x10: ("bltzal", "branch", False, True),
    0x11: ("bgezal", "branch", False, True),
    0x12: ("bltzall", "branch", True, True),
    0x13: ("bgezall", "branch", True, True),
    0x18: ("mtsab", "alu64", False, False),
    0x19: ("mtsah", "alu64", False, False),
}

# Primary opcodes (branches, loads/stores, immediates)
PRIMARY_IMM_OPS = {
    0x04: ("beq", "branch", False),
    0x05: ("bne", "branch", False),
    0x06: ("blez", "branch", False),
    0x07: ("bgtz", "branch", False),
    0x08: ("addi", "alu", False),
    0x09: ("addiu", "alu", False),
    0x0A: ("slti", "alu64", False),
    0x0B: ("sltiu", "alu64", False),
    0x0C: ("andi", "alu64", False),
    0x0D: ("ori", "alu64", False),
    0x0E: ("xori", "alu64", False),
    0x0F: ("lui", "alu", False),
    0x14: ("beql", "branch", True),
    0x15: ("bnel", "branch", True),
    0x16: ("blezl", "branch", True),
    0x17: ("bgtzl", "branch", True),
    0x18: ("daddi", "alu64", False),
    0x19: ("daddiu", "alu64", False),
    0x1A: ("ldl", "mem", False),
    0x1B: ("ldr", "mem", False),
    0x1E: ("lq", "mem128", False),
    0x1F: ("sq", "mem128", False),
    0x20: ("lb", "mem", False),
    0x21: ("lh", "mem", False),
    0x22: ("lwl", "mem", False),
    0x23: ("lw", "mem", False),
    0x24: ("lbu", "mem", False),
    0x25: ("lhu", "mem", False),
    0x26: ("lwr", "mem", False),
    0x27: ("lwu", "mem", False),
    0x28: ("sb", "mem", False),
    0x29: ("sh", "mem", False),
    0x2A: ("swl", "mem", False),
    0x2B: ("sw", "mem", False),
    0x2C: ("sdl", "mem", False),
    0x2D: ("sdr", "mem", False),
    0x2E: ("swr", "mem", False),
    0x2F: ("cache", "cop0", False),
    0x31: ("lwc1", "fpu", False),
    0x33: ("pref", "nop", False),
    0x36: ("lqc2", "vu0", False),
    0x37: ("ld", "mem", False),
    0x39: ("swc1", "fpu", False),
    0x3E: ("sqc2", "vu0", False),
    0x3F: ("sd", "mem", False),
}

# MMI (opcode 0x1C) subtables: (fct, mmiop) -> mnemonic
MMI_TOP = {
    0x00: "madd",
    0x01: "maddu",
    0x04: "plzcw",
    0x10: "mfhi1",
    0x11: "mthi1",
    0x12: "mflo1",
    0x13: "mtlo1",
    0x18: "mult1",
    0x19: ("multu1"),
    0x1A: "div1",
    0x1B: "divu1",
    0x20: "madd1",
    0x21: "maddu1",
    0x34: "psllh",
    0x36: "psrlh",
    0x37: "psrah",
    0x3C: "psllw",
    0x3E: "psrlw",
    0x3F: "psraw",
}

# MMI0 (fct=0x08), MMI1 (fct=0x28), MMI2 (fct=0x09), MMI3 (fct=0x29) keyed by (fct, sa/mmiop)
MMI_SUB = {
    # MMI0 (fct = 0x08)
    (0x08, 0x00): "paddw", (0x08, 0x01): "psubw", (0x08, 0x02): "pcgtw", (0x08, 0x03): "pmaxw",
    (0x08, 0x04): "paddh", (0x08, 0x05): "psubh", (0x08, 0x06): "pcgth", (0x08, 0x07): "pmaxh",
    (0x08, 0x08): "paddb", (0x08, 0x09): "psubb", (0x08, 0x0A): "pcgtb",
    (0x08, 0x10): "paddsw", (0x08, 0x11): "psubsw", (0x08, 0x12): "pextlw", (0x08, 0x13): "ppacw",
    (0x08, 0x14): "paddsh", (0x08, 0x15): "psubsh", (0x08, 0x16): "pextlh", (0x08, 0x17): "ppach",
    (0x08, 0x18): "paddsb", (0x08, 0x19): "psubsb", (0x08, 0x1A): "pextlb", (0x08, 0x1B): "ppacb",
    (0x08, 0x1E): "pext5", (0x08, 0x1F): "ppac5",
    # MMI1 (fct = 0x28)
    (0x28, 0x01): "pabsw", (0x28, 0x02): "pceqw", (0x28, 0x03): "pminw",
    (0x28, 0x04): "padsbh", (0x28, 0x05): "pabsh", (0x28, 0x06): "pceqh", (0x28, 0x07): "pminh",
    (0x28, 0x0A): "pceqb",
    (0x28, 0x10): "padduw", (0x28, 0x11): "psubuw", (0x28, 0x12): "pextuw",
    (0x28, 0x14): "padduh", (0x28, 0x15): "psubuh", (0x28, 0x16): "pextuh",
    (0x28, 0x18): "paddub", (0x28, 0x19): "psubub", (0x28, 0x1A): "pextub", (0x28, 0x1B): "qfsrv",
    # MMI2 (fct = 0x09)
    (0x09, 0x00): "pmaddw", (0x09, 0x02): "psllvw", (0x09, 0x03): "psrlvw",
    (0x09, 0x04): "pmsubw", (0x09, 0x08): "pmfhi", (0x09, 0x09): "pmflo",
    (0x09, 0x0A): "pinth", (0x09, 0x0C): "pmultw", (0x09, 0x0D): "pdivw", (0x09, 0x0E): "pcpyld",
    (0x09, 0x10): "pmaddh", (0x09, 0x11): "phmadh", (0x09, 0x12): "pand", (0x09, 0x13): "pxor",
    (0x09, 0x14): "pmsubh", (0x09, 0x15): "phmsbh", (0x09, 0x1A): "pexeh", (0x09, 0x1B): "prevh",
    (0x09, 0x1C): "pmulth", (0x09, 0x1D): "pdivbw", (0x09, 0x1E): "pexew", (0x09, 0x1F): "prot3w",
    # MMI3 (fct = 0x29)
    (0x29, 0x00): "pmadduw", (0x29, 0x03): "psravw",
    (0x29, 0x08): "pmthi", (0x29, 0x09): "pmtlo",
    (0x29, 0x0A): "pinteh", (0x29, 0x0C): "pmultuw", (0x29, 0x0D): "pdivuw", (0x29, 0x0E): "pcpyud",
    (0x29, 0x12): "por", (0x29, 0x13): "pnor", (0x29, 0x1A): "pexch", (0x29, 0x1B): "pcpyh",
    (0x29, 0x1E): "pexcw",
    # PMFHL / PMTHL (fct = 0x30 / 0x31)
    (0x30, 0x00): "pmfhl.lw", (0x30, 0x01): "pmfhl.uw", (0x30, 0x02): "pmfhl.slw",
    (0x30, 0x03): "pmfhl.lh", (0x30, 0x04): "pmfhl.sh",
    (0x31, 0x00): "pmthl.lw",
}

# COP1 (opcode 0x11) format=0x10 (S) and 0x14 (W)
COP1_S_OPS = {
    0x00: "add.s", 0x01: "sub.s", 0x02: "mul.s", 0x03: "div.s",
    0x04: "sqrt.s", 0x05: "abs.s", 0x06: "mov.s", 0x07: "neg.s",
    0x16: "rsqrt.s", 0x18: "adda.s", 0x19: "suba.s", 0x1A: "mula.s",
    0x1C: "madd.s", 0x1D: "msub.s", 0x1E: "madda.s", 0x1F: "msuba.s",
    0x24: "cvt.w.s", 0x28: "max.s", 0x29: "min.s",
    0x30: "c.f.s", 0x32: "c.eq.s", 0x34: "c.lt.s", 0x36: "c.le.s",
}

# COP2 / VU0 Macro Upper-style instructions (opcode 0x12, bit 25 = 1)
VU0_BC_OPS = {0x00: "vadd", 0x04: "vsub", 0x08: "vmadd", 0x0C: "vmsub", 0x10: "vmax", 0x14: "vmini", 0x18: "vmul"}
VU0_QI_OPS = {
    0x1C: "vmulq", 0x1D: "vmaxi", 0x1E: "vmuli", 0x1F: "vminii",
    0x20: "vaddq", 0x21: "vmaddq", 0x22: "vaddi", 0x23: "vmaddi",
    0x24: "vsubq", 0x25: "vmsubq", 0x26: "vsubi", 0x27: "vmsubi",
}
VU0_N3_OPS = {
    0x28: "vadd", 0x29: "vmadd", 0x2A: "vmul", 0x2B: "vmax",
    0x2C: "vsub", 0x2D: "vmsub", 0x2E: "vopmsub", 0x2F: "vmini",
    0x30: "viadd", 0x31: "visub", 0x32: "viaddi", 0x34: "viand", 0x35: "vior",
    0x38: "vcallms", 0x39: "vcallmsr",
}
VU0_ABC_OPS = {0x00: "vadda", 0x04: "vsuba", 0x08: "vmadda", 0x0C: "vmsuba", 0x18: "vmula"}
VU0_SP_OPS = {
    0x10: "vitof0", 0x11: "vitof4", 0x12: "vitof12", 0x13: "vitof15",
    0x14: "vftoi0", 0x15: "vftoi4", 0x16: "vftoi12", 0x17: "vftoi15",
    0x1C: "vmulaq", 0x1D: "vabs", 0x1E: "vmulai", 0x1F: "vclipw",
    0x20: "vaddaq", 0x21: "vmaddaq", 0x22: "vaddai", 0x23: "vmaddai",
    0x24: "vsubaq", 0x25: "vmsubaq", 0x26: "vsubai", 0x27: "vmsubai",
    0x28: "vadda", 0x29: "vmadda", 0x2A: "vmula",
    0x2C: "vsuba", 0x2D: "vmsuba", 0x2E: "vopmula", 0x2F: "vnop",
    0x30: "vmove", 0x31: "vmr32",
    0x34: "vlqi", 0x35: "vsqi", 0x36: "vlqd", 0x37: "vsqd",
    0x38: "vdiv", 0x39: "vsqrt", 0x3A: "vrsqrt", 0x3B: "vwaitq",
    0x3C: "vmtir", 0x3D: "vmfir", 0x3E: "vilwr", 0x3F: "viswr",
    0x40: "vrnext", 0x41: "vrget", 0x42: "vrinit", 0x43: "vrxor",
}


def decode(word: int, pc: int = 0) -> R5900Insn:
    """Decode a single 32-bit R5900 instruction word at `pc`."""
    if word == 0:
        return R5900Insn(word=0, pc=pc, mnemonic="nop", kind="nop", text="nop")

    op = (word >> 26) & 0x3F
    rs = (word >> 21) & 0x1F
    rt = (word >> 16) & 0x1F
    rd = (word >> 11) & 0x1F
    sa = (word >> 6) & 0x1F
    fct = word & 0x3F
    uimm = word & 0xFFFF
    simm = uimm - 0x10000 if (uimm & 0x8000) else uimm
    btgt = (pc + 4 + (simm << 2)) & 0xFFFFFFFF

    # 1. SPECIAL (opcode 0x00)
    if op == 0x00:
        if fct in SPECIAL_OPS:
            mn, kind = SPECIAL_OPS[fct]
            is_ret = mn == "jr" and rs == 31
            is_call = mn == "jalr"
            is_ind = mn in ("jr", "jalr")
            ds = is_ind
            return R5900Insn(
                word=word, pc=pc, mnemonic=mn, kind=kind,
                rs=rs, rt=rt, rd=rd, sa=sa,
                delay_slot=ds, is_call=is_call, is_return=is_ret, is_indirect=is_ind,
                text=f"{mn} {GPR_NAMES[rd]}, {GPR_NAMES[rs]}, {GPR_NAMES[rt]}"
            )
        return R5900Insn(word=word, pc=pc, mnemonic="unknown", kind="unknown", text=f".word 0x{word:08x}")

    # 2. REGIMM (opcode 0x01)
    if op == 0x01:
        if rt in REGIMM_OPS:
            mn, kind, likely, is_call = REGIMM_OPS[rt]
            ds = kind == "branch"
            return R5900Insn(
                word=word, pc=pc, mnemonic=mn, kind=kind,
                rs=rs, rt=rt, imm=simm, target=btgt if ds else 0,
                delay_slot=ds, likely=likely, is_call=is_call,
                text=f"{mn} {GPR_NAMES[rs]}, 0x{btgt:08x}" if ds else f"{mn} {GPR_NAMES[rs]}, {simm}"
            )
        return R5900Insn(word=word, pc=pc, mnemonic="unknown", kind="unknown", text=f".word 0x{word:08x}")

    # 3. J / JAL (opcode 0x02 / 0x03)
    if op in (0x02, 0x03):
        mn = "j" if op == 0x02 else "jal"
        jtgt = ((pc + 4) & 0xF0000000) | ((word & 0x03FFFFFF) << 2)
        return R5900Insn(
            word=word, pc=pc, mnemonic=mn, kind="jump",
            target=jtgt, delay_slot=True, is_call=(op == 0x03),
            text=f"{mn} 0x{jtgt:08x}"
        )

    # 4. COP0 (opcode 0x10)
    if op == 0x10:
        if rs == 0x00:
            return R5900Insn(word=word, pc=pc, mnemonic="mfc0", kind="cop0", rt=rt, rd=rd, text=f"mfc0 {GPR_NAMES[rt]}, ${rd}")
        if rs == 0x04:
            return R5900Insn(word=word, pc=pc, mnemonic="mtc0", kind="cop0", rt=rt, rd=rd, text=f"mtc0 {GPR_NAMES[rt]}, ${rd}")
        if rs == 0x08 and (rt & 0x1C) == 0:
            mn = ("bc0f", "bc0t", "bc0fl", "bc0tl")[rt & 3]
            return R5900Insn(word=word, pc=pc, mnemonic=mn, kind="branch", target=btgt, delay_slot=True, likely=(rt & 2) != 0, text=f"{mn} 0x{btgt:08x}")
        if rs == 0x10:
            c0 = {0x18: "eret", 0x38: "ei", 0x39: "di", 0x02: "tlbwi", 0x08: "tlbp", 0x01: "tlbr", 0x06: "tlbwr"}.get(fct, "cop0")
            return R5900Insn(word=word, pc=pc, mnemonic=c0, kind="cop0", text=c0)

    # 5. COP1 / FPU (opcode 0x11)
    if op == 0x11:
        if rs == 0x00:
            return R5900Insn(word=word, pc=pc, mnemonic="mfc1", kind="fpu", rt=rt, rd=rd, text=f"mfc1 {GPR_NAMES[rt]}, $f{rd}")
        if rs == 0x02:
            return R5900Insn(word=word, pc=pc, mnemonic="cfc1", kind="fpu", rt=rt, rd=rd, text=f"cfc1 {GPR_NAMES[rt]}, ${rd}")
        if rs == 0x04:
            return R5900Insn(word=word, pc=pc, mnemonic="mtc1", kind="fpu", rt=rt, rd=rd, text=f"mtc1 {GPR_NAMES[rt]}, $f{rd}")
        if rs == 0x06:
            return R5900Insn(word=word, pc=pc, mnemonic="ctc1", kind="fpu", rt=rt, rd=rd, text=f"ctc1 {GPR_NAMES[rt]}, ${rd}")
        if rs == 0x08 and (rt & 0x1C) == 0:
            mn = ("bc1f", "bc1t", "bc1fl", "bc1tl")[rt & 3]
            return R5900Insn(
                word=word, pc=pc, mnemonic=mn, kind="branch",
                target=btgt, delay_slot=True, likely=(rt & 2) != 0,
                text=f"{mn} 0x{btgt:08x}"
            )
        if rs == 0x10 and fct in COP1_S_OPS:
            mn = COP1_S_OPS[fct]
            return R5900Insn(word=word, pc=pc, mnemonic=mn, kind="fpu", rs=rd, rt=rt, rd=sa, text=f"{mn} $f{sa}, $f{rd}, $f{rt}")
        if rs == 0x14 and fct == 0x20:
            return R5900Insn(word=word, pc=pc, mnemonic="cvt.s.w", kind="fpu", rs=rd, rd=sa, text=f"cvt.s.w $f{sa}, $f{rd}")

    # 6. COP2 / VU0 Macro (opcode 0x12)
    if op == 0x12:
        if (word >> 25) & 1:
            dest = (word >> 21) & 0xF
            dstr = dest_mask_str(dest)
            bc = word & 3
            bc_ch = XYZW[bc]
            if fct < 0x1C and (fct & ~3) in VU0_BC_OPS:
                mn = f"{VU0_BC_OPS[fct & ~3]}{bc_ch}"
                return R5900Insn(word=word, pc=pc, mnemonic=mn, kind="vu0", rs=rd, rt=rt, rd=sa, dest_mask=dest, bc=bc, text=f"{mn}.{dstr} vf{sa}, vf{rd}, vf{rt}{bc_ch}")
            if fct in VU0_QI_OPS:
                mn = VU0_QI_OPS[fct]
                return R5900Insn(word=word, pc=pc, mnemonic=mn, kind="vu0", rs=rd, rt=rt, rd=sa, dest_mask=dest, text=f"{mn}.{dstr} vf{sa}, vf{rd}")
            if fct in VU0_N3_OPS:
                mn = VU0_N3_OPS[fct]
                return R5900Insn(word=word, pc=pc, mnemonic=mn, kind="vu0", rs=rd, rt=rt, rd=sa, dest_mask=dest, text=f"{mn}.{dstr} vf{sa}, vf{rd}, vf{rt}")
            if fct >= 0x3C:
                sp = (sa << 2) | bc
                if (sp < 0x10 or 0x18 <= sp < 0x1C) and (sp & ~3) in VU0_ABC_OPS:
                    mn = f"{VU0_ABC_OPS[sp & ~3]}{bc_ch}"
                    return R5900Insn(word=word, pc=pc, mnemonic=mn, kind="vu0", rs=rd, rt=rt, dest_mask=dest, bc=bc, text=f"{mn}.{dstr} ACC, vf{rd}, vf{rt}{bc_ch}")
                if sp in VU0_SP_OPS:
                    mn = VU0_SP_OPS[sp]
                    return R5900Insn(word=word, pc=pc, mnemonic=mn, kind="vu0", rs=rd, rt=rt, dest_mask=dest, text=f"{mn}.{dstr}")
        else:
            copop = rs & 0x1F
            if copop in (0x01, 0x02, 0x05, 0x06):
                mn = {0x01: "qmfc2", 0x02: "cfc2", 0x05: "qmtc2", 0x06: "ctc2"}[copop]
                kind = "mem128" if copop in (0x01, 0x05) else "vu0"
                return R5900Insn(word=word, pc=pc, mnemonic=mn, kind=kind, rt=rt, rd=rd, text=f"{mn} {GPR_NAMES[rt]}, ${rd}")
            if copop == 0x08 and (rt & 0x1C) == 0:
                mn = ("bc2f", "bc2t", "bc2fl", "bc2tl")[rt & 3]
                return R5900Insn(word=word, pc=pc, mnemonic=mn, kind="branch", target=btgt, delay_slot=True, likely=(rt & 2) != 0, text=f"{mn} 0x{btgt:08x}")

    # 7. MMI / R5900 Opcode 0x1C
    if op == 0x1C:
        if (fct, sa) in MMI_SUB:
            mn = MMI_SUB[(fct, sa)]
            return R5900Insn(word=word, pc=pc, mnemonic=mn, kind="mmi", rs=rs, rt=rt, rd=rd, sa=sa, text=f"{mn} {GPR_NAMES[rd]}, {GPR_NAMES[rs]}, {GPR_NAMES[rt]}")
        if fct in MMI_TOP:
            mn = MMI_TOP[fct]
            return R5900Insn(word=word, pc=pc, mnemonic=mn, kind="mmi", rs=rs, rt=rt, rd=rd, sa=sa, text=f"{mn} {GPR_NAMES[rd]}, {GPR_NAMES[rs]}, {GPR_NAMES[rt]}")

    # 8. Primary Immediate / Branch / Memory Opcodes
    if op in PRIMARY_IMM_OPS:
        mn, kind, likely = PRIMARY_IMM_OPS[op]
        ds = kind == "branch"
        return R5900Insn(
            word=word, pc=pc, mnemonic=mn, kind=kind,
            rs=rs, rt=rt, imm=simm if op not in (0x0C, 0x0D, 0x0E) else uimm,
            target=btgt if ds else 0, delay_slot=ds, likely=likely,
            text=f"{mn} {GPR_NAMES[rt]}, {GPR_NAMES[rs]}, 0x{btgt:08x}" if ds else f"{mn} {GPR_NAMES[rt]}, {simm}({GPR_NAMES[rs]})"
        )

    return R5900Insn(word=word, pc=pc, mnemonic="unknown", kind="unknown", text=f".word 0x{word:08x}")


def decode_blob(data: bytes, base_pc: int = 0x00100000) -> List[R5900Insn]:
    """Decode a contiguous byte slice of 32-bit little-endian R5900 instructions."""
    count = len(data) // 4
    words = struct.unpack(f"<{count}I", data[: count * 4])
    return [decode(w, base_pc + i * 4) for i, w in enumerate(words)]


def _self_test():
    """Run built-in KATs covering R5900 base, 64-bit, LQ/SQ, MMI, COP1, and VU0 Macro."""
    tests = [
        (0x00000000, "nop", "nop"),
        (0x27BDFFE0, "addiu", "alu"),
        (0x67BDFFE0, "daddiu", "alu64"),
        (0x0062080A, "movz", "alu64"),
        (0x0062080B, "movn", "alu64"),
        (0x7BF00010, "lq", "mem128"),
        (0x7FF00010, "sq", "mem128"),
        (0x70001428, "padduw", "mmi"),      # padduw $v0, $zero, $zero (crt0 clear 128-bit idiom)
        (0x70851389, "pcpyld", "mmi"),
        (0x708513A9, "pcpyud", "mmi"),
        (0x70851489, "pand", "mmi"),
        (0x708514A9, "por", "mmi"),
        (0x46020818, "adda.s", "fpu"),
        (0x4602081C, "madd.s", "fpu"),
        (0x4BE31080, "vaddx", "vu0"),
        (0x4BE009FF, "vclipw", "vu0"),
        (0xD8810000, "lqc2", "vu0"),
        (0xF8810000, "sqc2", "vu0"),
        (0x03E00008, "jr", "jump"),
    ]
    for word, exp_mn, exp_kind in tests:
        ins = decode(word, 0x00100000)
        assert ins.mnemonic == exp_mn and ins.kind == exp_kind, (
            f"0x{word:08X}: expected ({exp_mn}, {exp_kind}), got ({ins.mnemonic}, {ins.kind})"
        )
    print(f"r5900_decoder self-test: {len(tests)}/{len(tests)} PASSED")


LINK_BRANCHES = {"bltzal", "bgezal", "bltzall", "bgezall"}


def gpr_writes(i):
    """Set of GPR numbers (1..31) the instruction writes (0 never listed). Used by jump-table/constant analysis."""
    mn, k = i.mnemonic, i.kind
    out = set()
    if k in ("nop", "trap", "syscall", "branch", "unknown") and mn not in LINK_BRANCHES:
        return out
    if mn in LINK_BRANCHES or mn == "jal":
        out.add(31)
    elif mn == "jalr":
        out.add(i.rd if i.rd else 31)
    elif mn in ("jr", "j"):
        pass
    elif k in ("alu", "alu64"):
        if mn in ("mthi", "mtlo", "mtsa", "mtsab", "mtsah", "div", "divu"):
            pass
        elif mn in ("addiu", "addi", "daddiu", "daddi", "slti", "sltiu", "andi", "ori", "xori", "lui"):
            out.add(i.rt)
        else:
            out.add(i.rd)
    elif k == "mmi":
        if mn not in ("mthi1", "mtlo1", "div1", "divu1", "pmthl.lw"):
            out.add(i.rd)
    elif k in ("mem", "mem128"):
        if mn.startswith("l") or mn in ("qmfc2",):
            out.add(i.rt)
    elif k == "fpu":
        if mn in ("mfc1", "cfc1"):
            out.add(i.rt)
    elif k == "vu0":
        if mn == "cfc2":
            out.add(i.rt)
    elif k == "cop0":
        if mn == "mfc0":
            out.add(i.rt)
    out.discard(0)
    return out


def is_control(i):
    return bool(i.delay_slot)


if __name__ == "__main__":
    _self_test()
