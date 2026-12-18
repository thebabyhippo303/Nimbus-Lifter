# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Differential tests for the lifter on synthetic programs (no game code).

Each program is assembled with llvm-mc (mipsel, mips32r2), linked with ld.lld at 0x08804000, lifted with lift.py,
compiled with clang-20 together with tests/lift_harness.c and the reference interpreter, and run twice (large budget
and a tiny budget that forces unwinds/resumes).  The final state (GPRs, hi/lo, FPU bits, fcr31, scratch memory) must
match the reference interpreter and, for programs that only use encodings shared with MIPS32r2, qemu-mipsel running
the same ELF through a dump wrapper.  Allegrex-only encodings (.word) are compared against the interpreter only.

Env: LIFT_TEST_KEEP=1 keeps the work dirs; LIFT_TEST_OPT=-O0 changes the optimisation level.
"""
import os
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
TOOL = os.path.dirname(HERE)
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(TOOL)))
INC = os.path.join(ROOT, "runtime", "nimbus-cpu-psp", "include")
REF = os.path.join(ROOT, "runtime", "nimbus-cpu-psp", "ref")
sys.path.insert(0, TOOL)
import elf_psp  # noqa: E402

LLVM = "/usr/lib/llvm-20/bin"
MC = os.path.join(LLVM, "llvm-mc")
LLD = os.path.join(LLVM, "ld.lld")
CLANG = shutil.which("clang-20") or os.path.join(LLVM, "clang")
QEMU = shutil.which("qemu-mipsel")
CFLAGS = ["-std=c11", "-ffp-contract=off", "-fno-fast-math", "-fexcess-precision=standard", "-fwrapv",
          "-fno-strict-aliasing", "-fsigned-char", "-Wall", "-Wno-unused-label", "-Wno-unused-function",
          "-Wno-unused-variable", "-Werror=implicit-function-declaration"]
STACK = 0x10000
SCRATCH_LEN = 256

WRAP_HEAD = r"""
.set noreorder
.set noat
.text
.globl __start
__start:
  lui $29, %hi(stack_top)
  addiu $29, $29, %lo(stack_top)
""" + "".join("  or ${0}, $0, $0\n".format(n) for n in list(range(1, 29)) + [30, 31] if n != 29) + \
    "".join("  mtc1 $0, $f{0}\n".format(n) for n in range(32)) + r"""
  ctc1 $0, $31
  mthi $0
  mtlo $0
  jal test_main
  nop
  lui $26, %hi(dumparea)
  addiu $26, $26, %lo(dumparea)
""" + "".join("  sw ${0}, {1}($26)\n".format(n, 4 * n) for n in range(1, 32) if n not in (26, 27)) + r"""
  mfhi $27
  sw $27, 128($26)
  mflo $27
  sw $27, 132($26)
""" + "".join("  swc1 $f{0}, {1}($26)\n".format(n, 136 + 4 * n) for n in range(32)) + r"""
  cfc1 $27, $31
  sw $27, 264($26)
  ori $2, $0, 4004
  ori $4, $0, 1
  or $5, $26, $0
  ori $6, $0, 268
  syscall
  ori $2, $0, 4004
  ori $4, $0, 1
  lui $5, %hi(scratch)
  addiu $5, $5, %lo(scratch)
  ori $6, $0, 256
  syscall
  ori $2, $0, 4001
  or $4, $0, $0
  syscall
  nop
test_main:
"""

WRAP_TAIL = r"""
.data
.align 4
scratch:
{data}
.balign 4
.space {pad}
.bss
.align 4
dumparea: .space 512
stack: .space {stack}
stack_top:
"""

PROGRAMS = {}
QEMU_OK = {}


def prog(name, body, data="", qemu=True):
    PROGRAMS[name] = (body, data)
    QEMU_OK[name] = qemu


prog("loop_delay_slots", r"""
  or $2, $0, $0
  ori $3, $0, 100
1: addu $2, $2, $3
  addiu $3, $3, -1
  bne $3, $0, 1b
  sll $4, $2, 1          # slot runs every iteration
  ori $5, $0, 7
  beq $5, $0, 2f
  addiu $6, $0, 11       # slot runs although not taken
  addiu $6, $6, 1
2: jr $31
  addiu $7, $0, 3        # slot of the return
""")

prog("branch_likely", r"""
  ori $2, $0, 5
  ori $3, $0, 5
  beql $2, $3, 1f
  addiu $4, $0, 1        # executed (taken)
  addiu $4, $0, 99
1: bnel $2, $3, 2f
  addiu $5, $0, 1        # annulled (not taken)
  addiu $6, $0, 2
2: ori $7, $0, 0
  ori $8, $0, 10
3: addiu $7, $7, 1
  bnel $7, $8, 3b
  addiu $9, $9, 2        # runs only on taken iterations (9 times)
  blezl $0, 4f
  addiu $10, $0, 5       # taken (0 <= 0)
  addiu $10, $0, 77
4: bgtzl $0, 5f
  addiu $11, $0, 9       # annulled
5: jr $31
  nop
""")

prog("unaligned_lwl_lwr", r"""
  lui $16, %hi(scratch)
  addiu $16, $16, %lo(scratch)
  lw $2, 0($16)
  lw $3, 4($16)
  ori $4, $0, 0x1234
  lui $4, 0xA1B2
  ori $4, $4, 0xC3D4
  lwl $5, 3($16)
  lwr $5, 0($16)
  lwl $6, 4($16)
  lwr $6, 1($16)
  lwl $7, 5($16)
  lwr $7, 2($16)
  lwl $8, 6($16)
  lwr $8, 3($16)
  lui $9, 0x5555
  lwl $9, 9($16)         # unpaired
  lui $10, 0x6666
  lwr $10, 10($16)       # unpaired
  swl $4, 19($16)
  swr $4, 16($16)
  swl $4, 24($16)
  swr $4, 21($16)
  swl $4, 34($16)
  swr $4, 31($16)
  swl $4, 41($16)        # unpaired
  swr $4, 46($16)        # unpaired
  lh $11, 2($16)
  lhu $12, 2($16)
  lb $13, 7($16)
  lbu $14, 7($16)
  sb $4, 50($16)
  sh $4, 52($16)
  jr $31
  nop
""", data=".byte " + ",".join(str((i * 37 + 11) & 255) for i in range(64)))

prog("muldiv", r"""
  lui $2, 0x8000
  ori $3, $0, 7
  addiu $4, $0, -3
  mult $2, $4
  mfhi $5
  mflo $6
  multu $2, $4
  mfhi $7
  mflo $8
  bne $3, $0, 1f         # divide-by-zero check: break is never executed
  div $0, $4, $3
  break 7
1: mfhi $9
  mflo $10
  teq $3, $0, 7          # conditional trap, not taken
  addi $1, $3, 5         # overflow-checked add, no overflow
  divu $0, $4, $3
  mfhi $11
  mflo $12
  addiu $13, $0, -100
  div $0, $13, $3
  mfhi $14
  mflo $15
  mthi $3
  mtlo $4
  mfhi $16
  mflo $17
  sltu $18, $4, $3
  slt $19, $4, $3
  sltiu $20, $3, -1
  slti $21, $4, -2
  nor $22, $4, $3
  sra $23, $4, 3
  srl $24, $4, 3
  srav $25, $2, $3
  rotr $28, $2, 5
  jr $31
  nop
""")

prog("bitfield_r2", r"""
  lui $2, 0x1234
  ori $2, $2, 0x8678
  ext $3, $2, 4, 12
  ext $4, $2, 0, 32
  or $5, $0, $0
  ins $5, $2, 8, 8
  addiu $6, $0, -1
  ins $6, $0, 3, 5
  seb $7, $2
  seh $8, $2
  wsbh $9, $2
  ori $10, $0, 9
  rotrv $11, $2, $10
  movz $12, $2, $0
  movn $13, $2, $0
  movn $14, $2, $2
  jr $31
  nop
""")

prog("fpu_ops", r"""
  lui $16, %hi(scratch)
  addiu $16, $16, %lo(scratch)
  lwc1 $f0, 0($16)
  lwc1 $f1, 4($16)
  lwc1 $f2, 8($16)
  add.s $f3, $f0, $f1
  sub.s $f4, $f0, $f1
  mul.s $f5, $f0, $f1
  div.s $f6, $f0, $f1
  sqrt.s $f7, $f2
  abs.s $f8, $f4
  neg.s $f9, $f0
  mov.s $f10, $f1
  trunc.w.s $f11, $f6
  round.w.s $f12, $f6
  ceil.w.s $f13, $f6
  floor.w.s $f14, $f6
  cvt.w.s $f15, $f9
  mfc1 $2, $f11
  ori $3, $0, 1000
  mtc1 $3, $f16
  cvt.s.w $f17, $f16
  lwc1 $f18, 12($16)     # 2.5
  round.w.s $f19, $f18   # -> 2 (even)
  lwc1 $f20, 16($16)     # -2.5
  round.w.s $f21, $f20   # -> -2
  floor.w.s $f22, $f20
  ceil.w.s $f23, $f20
  c.lt.s $f0, $f1
  bc1t 1f
  ori $4, $0, 1
  ori $4, $0, 2
1: c.eq.s $f0, $f0
  bc1fl 2f
  ori $5, $0, 1          # annulled: condition true -> bc1f not taken
  ori $6, $0, 3
2: c.ule.s $f1, $f0
  cfc1 $7, $31
  srl $7, $7, 23         # only the condition bit: IEEE cause/flag bits are not modelled (documented limitation)
  andi $7, $7, 1
  bc1f 3f
  nop
  ori $8, $0, 4
3: swc1 $f5, 32($16)
  swc1 $f17, 36($16)
  ori $9, $0, 3          # round toward -inf via fcr31
  ctc1 $9, $31
  cvt.w.s $f24, $f6
  ctc1 $0, $31
  jr $31
  nop
""", data=".float 3.75, -1.5, 2.0, 2.5, -2.5")

prog("jump_table", r"""
  or $2, $0, $0
  or $16, $0, $0
1: sltiu $3, $16, 5
  beq $3, $0, 9f
  sll $4, $16, 2
  lui $1, %hi(jtab)
  addu $1, $1, $4
  lw $5, %lo(jtab)($1)
  jr $5
  nop
10: b 8f
  addiu $2, $2, 1
11: b 8f
  addiu $2, $2, 10
12: b 8f
  addiu $2, $2, 100
13: b 8f
  addiu $2, $2, 1000
14: addiu $2, $2, 10000
8: b 1b
  addiu $16, $16, 1
9: jr $31
  nop
.section .rodata
.align 2
jtab: .word 10b, 11b, 12b, 13b, 14b
.text
""")

prog("nested_calls", r"""
  addiu $29, $29, -16
  sw $31, 12($29)
  jal fib
  ori $4, $0, 12         # argument in the delay slot
  or $16, $2, $0
  jal leaf
  ori $4, $0, 5
  or $17, $2, $0
  lw $31, 12($29)
  jr $31
  addiu $29, $29, 16
leaf:
  jr $31
  sll $2, $4, 3
fib:
  sltiu $1, $4, 2
  beq $1, $0, 1f
  nop
  jr $31
  or $2, $4, $0
1: addiu $29, $29, -16
  sw $31, 12($29)
  sw $16, 8($29)
  sw $4, 4($29)
  jal fib
  addiu $4, $4, -1
  or $16, $2, $0
  lw $4, 4($29)
  jal fib
  addiu $4, $4, -2
  addu $2, $2, $16
  lw $16, 8($29)
  lw $31, 12($29)
  jr $31
  addiu $29, $29, 16
""")

prog("jalr_pointers", r"""
  addiu $29, $29, -16
  sw $31, 12($29)
  lui $16, %hi(ftab)
  addiu $16, $16, %lo(ftab)
  or $17, $0, $0
  or $18, $0, $0
1: sll $1, $18, 2
  addu $1, $1, $16
  lw $25, 0($1)
  jalr $25
  or $4, $18, $0
  addu $17, $17, $2
  addiu $18, $18, 1
  sltiu $1, $18, 3
  bne $1, $0, 1b
  nop
  lui $25, %hi(fd)
  addiu $25, $25, %lo(fd)
  jalr $8, $25           # link into $8; fd returns with jr $8 (non-ra return -> dispatcher)
  ori $4, $0, 40
  lui $9, %hi(2f)
  addiu $9, $9, %lo(2f)
  jr $9                  # computed jump to a label with no table
  nop
  ori $17, $0, 0
2: lw $31, 12($29)
  jr $31
  addiu $29, $29, 16
fa: jr $31
  addiu $2, $4, 1
fb: jr $31
  sll $2, $4, 4
fc: addiu $2, $4, 100
  jr $31
  nop
fd: addiu $19, $4, 5
  jr $8
  nop
.section .rodata
.align 2
ftab: .word fa, fb, fc
.text
""")

prog("bal_link_branches", r"""
  addiu $29, $29, -16
  sw $31, 12($29)
  bal sub1
  ori $4, $0, 3
  or $16, $2, $0
  addiu $5, $0, -1
  bltzal $5, sub1        # taken
  ori $4, $0, 4
  addu $16, $16, $2
  bgezal $5, sub1        # not taken but links
  ori $4, $0, 5
  or $17, $31, $0
  lw $31, 12($29)
  jr $31
  addiu $29, $29, 16
sub1: jr $31
  addiu $2, $4, 1000
""")

prog("long_loop_budget", r"""
  or $2, $0, $0
  lui $3, 0x1
1: addiu $3, $3, -1
  andi $4, $3, 7
  bnel $4, $0, 2f
  addu $2, $2, $3
  xor $2, $2, $3
2: bgtz $3, 1b
  nop
  jr $31
  nop
""")

# Allegrex-only encodings (interpreter oracle only): madd/msub family, max/min, clz/clo, bitrev, wsbw, div by zero
prog("allegrex_only", r"""
  lui $2, 0x0001
  ori $3, $0, 0x30
  addiu $4, $0, -5
  mult $2, $3
  .word 0x0044001c       # madd $2, $4
  mfhi $5
  mflo $6
  .word 0x0044001d       # maddu $2, $4
  mfhi $7
  mflo $8
  .word 0x0044002e       # msub $2, $4
  mfhi $9
  mflo $10
  .word 0x0083582c       # max $11, $4, $3
  .word 0x0083602d       # min $12, $4, $3
  .word 0x00406816       # clz $13, $2
  .word 0x00807017       # clo $14, $4
  .word 0x7c027d20 | 0   # placeholder replaced below
  div $0, $4, $0
  mfhi $16
  mflo $17
  divu $0, $4, $0
  mfhi $18
  mflo $19
  jr $31
  nop
""", qemu=False)


def _fix_allegrex(body):
    # bitrev $15, $2 = SPECIAL3 fn 0x20, sa 0x14: 0x7c000520 | rt<<16 | rd<<11 ; wsbw $24, $2 sa 3
    bitrev = 0x7C000000 | (2 << 16) | (15 << 11) | (0x14 << 6) | 0x20
    wsbw = 0x7C000000 | (2 << 16) | (24 << 11) | (0x03 << 6) | 0x20
    return body.replace(".word 0x7c027d20 | 0   # placeholder replaced below",
                        ".word 0x%08x\n  .word 0x%08x" % (bitrev, wsbw))


def _read(path):
    with open(path, "rb") as fh:
        return fh.read()


def run(cmd, **kw):
    p = subprocess.run(cmd, capture_output=True, text=kw.pop("text", True), **kw)
    return p


@unittest.skipUnless(os.path.exists(MC) and os.path.exists(LLD) and CLANG, "llvm-mc/ld.lld/clang-20 missing")
class LiftDifferential(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.work = tempfile.mkdtemp(prefix="psplift-")
        cls.ref_obj = os.path.join(cls.work, "ref.o")
        p = run([CLANG, "-O1", "-c", "-I", INC, "-I", REF] + CFLAGS + [os.path.join(REF, "allegrex_ref.c"), "-o", cls.ref_obj])
        assert p.returncode == 0, p.stderr
        cls.harness_obj = os.path.join(cls.work, "harness.o")
        p = run([CLANG, "-O1", "-c", "-I", INC, "-I", REF] + CFLAGS + [os.path.join(HERE, "lift_harness.c"), "-o", cls.harness_obj])
        assert p.returncode == 0, p.stderr
        cls.stats = []

    @classmethod
    def tearDownClass(cls):
        if not os.environ.get("LIFT_TEST_KEEP"):
            shutil.rmtree(cls.work, ignore_errors=True)
        else:
            print("kept", cls.work)
        for s in cls.stats:
            print(s)

    def build(self, name):
        body, data = PROGRAMS[name]
        body = _fix_allegrex(body)
        d = os.path.join(self.work, name)
        os.makedirs(d, exist_ok=True)
        asm = WRAP_HEAD + body + WRAP_TAIL.format(data=data or ".space 4", pad=SCRATCH_LEN + 16, stack=STACK)
        with open(os.path.join(d, "p.s"), "w") as fh:
            fh.write(asm)
        p = run([MC, "-triple=mipsel", "-mcpu=mips32r2", "-filetype=obj", os.path.join(d, "p.s"), "-o", os.path.join(d, "p.o")])
        self.assertEqual(p.returncode, 0, p.stderr)
        elf = os.path.join(d, "p.elf")
        p = run([LLD, "-static", "-e", "__start", "--image-base=0x08800000", "-Ttext=0x08804000", "--no-rosegment", os.path.join(d, "p.o"), "-o", elf])
        self.assertEqual(p.returncode, 0, p.stderr)
        p = run([os.path.join(LLVM, "llvm-nm"), elf])
        syms = {}
        for l in p.stdout.splitlines():
            f = l.split()
            if len(f) == 3:
                syms[f[2]] = int(f[0], 16)
        raw = _read(elf)
        e = elf_psp.PspElf(raw)
        with open(os.path.join(d, "mem.img"), "wb") as fh:
            for s in e.segments:
                if s.type == 1 and s.filesz:
                    fh.write(struct.pack("<II", s.vaddr, s.filesz))
                    fh.write(raw[s.offset:s.offset + s.filesz])
        return d, elf, syms

    def lift_and_compile(self, d, elf, entry, opt):
        out = os.path.join(d, "lift")
        p = run([sys.executable, "-I", os.path.join(TOOL, "lift.py"), "--test-elf", elf, "--entry", hex(entry),
                 "--out", out, "--tus", "3"])
        self.assertEqual(p.returncode, 0, p.stdout + p.stderr)
        exe = os.path.join(d, "run" + opt)
        # split build (3 function TUs + dispatch + module) exercises split_tu.py too
        split = os.path.join(out, "split")
        srcs = [os.path.join(split, l.strip()) for l in _read(os.path.join(split, "MANIFEST.txt")).decode().splitlines() if l.strip()]
        p = run([CLANG, opt, "-I", INC, "-I", REF, "-I", split] + CFLAGS + srcs + [self.harness_obj, self.ref_obj, "-lm", "-o", exe])
        self.assertEqual(p.returncode, 0, p.stderr[:4000])
        return exe

    def check(self, name):
        d, elf, syms = self.build(name)
        opt = os.environ.get("LIFT_TEST_OPT", "-O1")
        exe = self.lift_and_compile(d, elf, syms["test_main"], opt)
        results = {}
        for budget in (1 << 30, 5):
            lo, ro = os.path.join(d, "lifted%d.bin" % budget), os.path.join(d, "ref%d.bin" % budget)
            p = run([exe, os.path.join(d, "mem.img"), hex(syms["test_main"]), hex(syms["stack_top"]),
                     hex(syms["scratch"]), str(SCRATCH_LEN), str(budget), lo, ro])
            self.assertEqual(p.returncode, 0, "%s budget %d: %s %s" % (name, budget, p.stdout, p.stderr))
            a, b = _read(lo), _read(ro)
            self.assertEqual(diff_state(a, b), [], "%s budget %d lifted vs ref" % (name, budget))
            results[budget] = (a, p.stdout.strip().replace("\n", "; "))
        qemu = "skipped"
        if QEMU and QEMU_OK[name]:
            p = run([QEMU, elf], text=False)
            self.assertEqual(p.returncode, 0, p.stderr)
            q = p.stdout
            self.assertEqual(len(q), 268 + SCRATCH_LEN)
            self.assertEqual(diff_state(results[1 << 30][0], q, skip_regs=(26, 27, 31)), [], "%s lifted vs qemu" % name)
            qemu = "match"
        self.stats.append("%-20s ref=match qemu=%s | %s" % (name, qemu, results[5][1]))


def _test_fatal_and_trap_candidates(self):
        """Unsupported instructions in reached code fail the build (no output); --trap-candidates emits counted traps."""
        PROGRAMS["_fatal"] = (r"""
  ori $2, $0, 1
  .word 0x70000000       # halt (privileged): never translated
  jr $31
  nop
""", "")
        try:
            d, elf, syms = self.build("_fatal")
        finally:
            del PROGRAMS["_fatal"]
        out = os.path.join(d, "lift")
        p = run([sys.executable, "-I", os.path.join(TOOL, "lift.py"), "--test-elf", elf, "--entry", hex(syms["test_main"]),
                 "--out", out])
        self.assertEqual(p.returncode, 1, p.stderr)
        self.assertFalse(os.path.exists(os.path.join(out, "lifted.c")))
        import json
        errs = json.loads(_read(os.path.join(out, "unsupported.json")))
        self.assertEqual([(e["address"], e["word"]) for e in errs], [("%08x" % (syms["test_main"] + 4), "70000000")])
        p = run([sys.executable, "-I", os.path.join(TOOL, "lift.py"), "--test-elf", elf, "--entry", hex(syms["test_main"]),
                 "--out", out, "--trap-candidates"])
        self.assertEqual(p.returncode, 0, p.stderr)
        q = json.loads(_read(os.path.join(out, "lifted.c.qualification.json")))
        self.assertEqual(q["native_trap_candidates"], 1)
        self.assertFalse(any(v for k, v in q.items() if k.endswith("qualified")))


LiftDifferential.test_fatal_and_trap_candidates = _test_fatal_and_trap_candidates


def _vw(*parts):
    v = 0
    for x in parts:
        v |= x
    return ".word 0x%08x" % v


_LVQ, _SVQ, _LVS, _SVS, _MFVC, _MTVC = 0xd8000000, 0xf8000000, 0xc8000000, 0xe8000000, 0x48600000, 0x48e00000
_VFPU_BODY = "\n".join([
    "  lui $16, %hi(scratch)", "  addiu $16, $16, %lo(scratch)",
    "  " + _vw(_LVQ, 16 << 21, 4 << 16, 0),                    # lv.q C100, 0($16)
    "  " + _vw(_SVQ, 16 << 21, 4 << 16, 32, 1),                # sv.q R100, 32($16)   (row view of the same matrix)
    "  " + _vw(_LVS, 16 << 21, (0x4b & 31) << 16, 8, 0x4b >> 5),  # lv.s S(0x4b), 8($16)
    "  " + _vw(_MFVC, 5 << 16, 0x4b),                          # mfv $5, S(0x4b)
    "  lui $6, 0x1234", "  ori $6, $6, 0x5678",
    "  " + _vw(_MTVC, 6 << 16, 0x05),                          # mtv $6, S(0x05)
    "  " + _vw(_MFVC, 7 << 16, 0x83),                          # mfvc $7, CC
    "  " + _vw(_SVQ, 16 << 21, 4 << 16, 64),                   # sv.q C100, 64($16)
    "  " + _vw(_SVS, 16 << 21, (0x4b & 31) << 16, 80, 0x4b >> 5),  # sv.s S(0x4b), 80($16)
    "  " + _vw(_LVQ, 16 << 21, (0x3d & 31) << 16, 16, 0x3d >> 5),  # lv.q R(0x3d) (row, x=1, m=7), 16($16)
    "  " + _vw(_SVQ, 16 << 21, (0x1d & 31) << 16, 96),            # sv.q C(0x1d) (column, x=1, m=7), 96($16)
    "  jr $31", "  nop"])


def _test_vfpu_inline_matches_helpers(self):
    """Inline lv.s/lv.q/sv.s/sv.q/mfv/mtv/mfvc vs the runtime's helpers (runtime/nimbus-cpu-psp/src/nimbus_vfpu.c)."""
    vsrc = os.path.join(ROOT, "runtime", "nimbus-cpu-psp", "src")
    if not os.path.exists(os.path.join(vsrc, "nimbus_vfpu.c")):
        self.skipTest("runtime VFPU sources missing")
    PROGRAMS["_vfpu"] = (_VFPU_BODY, ".byte " + ",".join(str((i * 29 + 3) & 255) for i in range(128)))
    try:
        d, elf, syms = self.build("_vfpu")
    finally:
        del PROGRAMS["_vfpu"]
    vobj = os.path.join(self.work, "vfpu.o")
    if not os.path.exists(vobj):
        p = run([CLANG, "-O1", "-c", "-I", INC, "-I", vsrc] + CFLAGS + [os.path.join(vsrc, "nimbus_vfpu.c"), "-o", vobj])
        self.assertEqual(p.returncode, 0, p.stderr[:3000])
    dumps = []
    for flag in ([], ["--no-vfpu-inline"]):
        out = os.path.join(d, "lift%d" % len(flag))
        p = run([sys.executable, "-I", os.path.join(TOOL, "lift.py"), "--test-elf", elf, "--entry", hex(syms["test_main"]),
                 "--out", out] + flag)
        self.assertEqual(p.returncode, 0, p.stdout + p.stderr)
        src = _read(os.path.join(out, "lifted.c")).decode()
        self.assertEqual("nimbus_vfpu_lv_q(" in src, bool(flag))
        exe = os.path.join(d, "run%d" % len(flag))
        p = run([CLANG, "-O1", "-I", INC, "-I", REF] + CFLAGS + [os.path.join(out, "lifted.c"), self.harness_obj,
                                                                 self.ref_obj, vobj, "-lm", "-o", exe])
        self.assertEqual(p.returncode, 0, p.stderr[:3000])
        lo, ro = os.path.join(d, "l%d.bin" % len(flag)), os.path.join(d, "r%d.bin" % len(flag))
        p = run([exe, os.path.join(d, "mem.img"), hex(syms["test_main"]), hex(syms["stack_top"]), hex(syms["scratch"]),
                 str(SCRATCH_LEN), "5", lo, ro])
        self.assertIn("LIFTED dispatches", p.stdout)
        self.assertNotIn("LIFTED trap", p.stdout)        # (the reference interpreter has no VFPU: its rc is ignored)
        dumps.append(_read(lo))
    self.assertEqual(diff_state(dumps[0], dumps[1]), [])
    self.assertNotEqual(dumps[0][268 + 32:268 + 48], b"\0" * 16)


LiftDifferential.test_vfpu_inline_matches_helpers = _test_vfpu_inline_matches_helpers


def diff_state(a, b, skip_regs=(31,)):
    out = []
    for k in range(0, len(a), 4):
        if k < 128 and (k // 4) in skip_regs:
            continue
        if a[k:k + 4] != b[k:k + 4]:
            if k < 128:
                what = "r%d" % (k // 4)
            elif k < 136:
                what = ("hi", "lo")[(k - 128) // 4]
            elif k < 264:
                what = "f%d" % ((k - 136) // 4)
            elif k < 268:
                what = "fcr31"
            else:
                what = "mem+%d" % (k - 268)
            out.append("%s: %s != %s" % (what, a[k:k + 4].hex(), b[k:k + 4].hex()))
    return out


for _n in PROGRAMS:
    setattr(LiftDifferential, "test_" + _n, (lambda n: lambda self: self.check(n))(_n))

if __name__ == "__main__":
    unittest.main()
