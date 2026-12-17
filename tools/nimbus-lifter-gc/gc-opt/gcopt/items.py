# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Instruction-level view of one C function of a generated tree.

A function body (the lines between its header and closing brace) becomes a list of items:
  ('label', lines)  a label line plus the label's own prologue lines (ctx->pc = ...; ctx->downcount -= N;)
  ('insn', lines)   a `    // ADDR: insn` comment and every line up to the next label or instruction comment
  ('other', lines)  anything before the first label/instruction (the pc switch, declarations, ...)
Joining every item's lines gives the body back unchanged.
"""
import re

from .tree import INSN, LABEL

PRE_OK = re.compile(r'^    (ctx->pc = 0x[0-9A-F]{8}u;|ctx->downcount -= \d+;)$')


class Item:
    __slots__ = ('kind', 'lines', 'addr', 'mn', 'ops', 'label')

    def __init__(self, kind, lines):
        self.kind = kind
        self.lines = lines
        self.addr = self.mn = self.ops = self.label = None
        if kind == 'insn':
            m = INSN.match(lines[0])
            self.addr, self.mn, self.ops = int(m.group(1), 16), m.group(2), m.group(3)
        elif kind == 'label':
            self.label = LABEL.match(lines[0]).group(1)

    def pre_ok(self):
        """a label item whose prologue is only pc / downcount bookkeeping"""
        return all(PRE_OK.match(l) or not l.strip() for l in self.lines[1:])


def parse_body(lines):
    items = []
    cur_kind, cur = 'other', []
    for l in lines:
        if LABEL.match(l):
            if cur:
                items.append(Item(cur_kind, cur))
            cur_kind, cur = 'label', [l]
            continue
        if INSN.match(l):
            if cur_kind == 'label' and all(PRE_OK.match(x) or not x.strip() for x in cur[1:]):
                items.append(Item(cur_kind, cur))
                cur_kind, cur = 'insn', [l]
                continue
            if cur:
                items.append(Item(cur_kind, cur))
            cur_kind, cur = 'insn', [l]
            continue
        cur.append(l)
    if cur:
        items.append(Item(cur_kind, cur))
    return items


def join(items):
    out = []
    for it in items:
        out.extend(it.lines)
    return out
