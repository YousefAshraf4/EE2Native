"""The part of the rabbitizer package that EE2Native uses, on top of the same C code compiled for web pages."""
from enum import Enum

from ee2n_page import decode, instruction_text  # functions of worker.js


class Abi(Enum):
    N32 = 0


class InstrCategory(Enum):
    R5900 = 0


class TrinaryValue(Enum):
    FALSE = 0


class config:                                                 # site/disasm.c sets what the real module keeps here
    regNames_gprAbiNames = Abi.N32


class Instruction:
    __slots__ = ("word", "vram", "kind", "target", "flag_r5900DisasmAsData")

    def __init__(self, word, vram=0, category=InstrCategory.R5900):
        self.word, self.vram = word, vram
        self.kind, self.target = divmod(int(decode(word, vram)), 1 << 32)

    def isValid(self):
        return bool(self.kind & 1)

    def isBranch(self):
        return bool(self.kind & 2)

    def getBranchVramGeneric(self):
        return self.target

    def disassemble(self, immOverride=""):
        return instruction_text(self.word, self.vram, immOverride)
