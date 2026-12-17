# Copyright (c) 2026 The Nimbus Project. All rights reserved.
"""Versioned game inputs and per-function policy, stored as JSON-compatible YAML."""
from dataclasses import dataclass
import json
from pathlib import Path
import re


@dataclass(frozen=True)
class FunctionOptions:
    budget: int = 256
    passes: tuple[str,...] = ()
    mutable: bool = False
    hand: str | None = None

    def as_dict(self):
        return {'budget':self.budget,'passes':list(self.passes),'mutable':self.mutable,'hand':self.hand}


class Game:
    def __init__(self,path):
        self.path=Path(path).resolve()
        self.data=json.loads(self.path.read_text())
        if self.data.get('schema')!=1:raise ValueError('unsupported game configuration schema')
        if not re.fullmatch('[A-Z0-9]{6}',self.data.get('game','')):raise ValueError('invalid game ID')
        self.defaults=self.data.get('defaults',{})
        self.functions=self.data.get('functions',{})
        self.options(None)
        for name in self.functions:
            if not re.fullmatch('func_[0-9A-F]{8}',name):raise ValueError('invalid function option key: '+name)
            self.options(name)

    def input(self,key):
        value=self.data.get('inputs',{}).get(key)
        if value is None:return None
        path=Path(value.replace('{home}',str(Path.home())))
        return str(path if path.is_absolute() else (self.path.parent/path).resolve())

    def options(self,symbol):
        values=self.defaults|self.functions.get(symbol,{})
        extra=values.keys()-{'budget','passes','mutable','hand'}
        if extra:raise ValueError('unknown function options: '+', '.join(sorted(extra)))
        result=FunctionOptions(values.get('budget',256),tuple(values.get('passes',())),
                               values.get('mutable',False),values.get('hand'))
        if not isinstance(result.budget,int) or result.budget<=0:raise ValueError('invalid function budget')
        if not isinstance(result.mutable,bool):raise ValueError('mutable must be boolean')
        if result.passes:raise ValueError('no optimization passes are qualified in this compiler revision')
        if result.hand is not None:raise ValueError('hand attachment requires a validated registry entry')
        return result


def load(name):
    path=Path(__file__).parent/'games'/(name+'.yaml') if re.fullmatch('[A-Z0-9]{6}',name) else Path(name)
    return Game(path)
