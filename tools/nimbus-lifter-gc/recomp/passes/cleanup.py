# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Discard unused pure SSA definitions (including reads of unselected fields)."""
from dataclasses import replace
from ..ir.ops import Expr,Value


def prune(nodes):
    def used(value):
        if isinstance(value,Value):return {value}
        if isinstance(value,Expr):return set().union(*(used(a) for a in value.args))
        if isinstance(value,tuple):return set().union(*(used(a) for a in value))
        return set()
    while True:
        references=set().union(*(used(n.args) for n in nodes))
        # Nested branch statements carry uses too.
        def nested(rows):
            refs=set()
            for n in rows:
                refs.update(used(n.args))
                if n.op=='if':refs.update(nested(n.args[1]));refs.update(nested(n.args[2]))
            return refs
        references.update(nested(nodes))
        def filter_rows(rows):
            result=[]
            for n in rows:
                if n.op=='let' and n.result not in references:continue
                if n.op=='if':n=replace(n,args=(n.args[0],tuple(filter_rows(n.args[1])),tuple(filter_rows(n.args[2]))))
                result.append(n)
            return result
        result=filter_rows(nodes)
        if result==nodes:return result
        nodes=result
