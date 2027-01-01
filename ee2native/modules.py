"""Code that is not in the main program: stages and libraries that a game loads while it runs, and further programs.

When a port meets such code, it interprets it and leaves a copy of the memory. This module finds the functions in the
copy and writes them as a small program that the recompiler can read. Several modules may belong at one address, so the
port compares the code in memory (`hash_code`) before it uses a translated function.
"""
import bisect
import json
import re
import struct
from array import array

from . import detect
from .elf import Elf

RAM = 32 * 1024 * 1024
_MASK = (1 << 64) - 1


def hash_code(code):
    """The same sum as PS2Runtime::hashCode."""
    value = 0xCBF29CE484222325
    for (word,) in struct.iter_unpack("<I", code[:len(code) & ~3]):
        value = ((value ^ word) * 0x100000001B3) & _MASK
    return value


def _is_call(word):
    return word >> 26 == 3 or word >> 26 == 0 and word & 63 == 9


class Memory:
    """A copy of the PS2's memory, next to the main program that it came from."""

    def __init__(self, data, elf):
        self.data = data
        self.words = array("I")
        self.words.frombytes(data)
        if struct.pack("=I", 1) != struct.pack("<I", 1):
            self.words.byteswap()
        self.elf = elf

    def word(self, addr):
        return self.words[addr >> 2] if 0 <= addr < RAM and not addr & 3 else None

    def original(self, addr):
        """True where the code of the main program is still in place."""
        code = self.elf.read(addr, 32)
        return len(code) >= 8 and any(lo <= addr < hi for lo, hi in self.elf.code_ranges()) and \
            self.data[addr:addr + len(code)] == code


def _reached(memory, entries):
    """Every function that the entries lead to by calls and jumps, as word indexes."""
    words, found, waiting = memory.words, set(), [e >> 2 for e in entries]
    reader = detect._Reader(0, words, memory.word, set(waiting))
    while waiting:
        begin = waiting.pop()
        if begin in found or not 0 < begin < len(words) or not words[begin] and not words[begin + 1]:
            continue
        end, _ = reader.function(begin)
        if end - begin > 0x8000 or sum(not detect.valid(w) for w in words[begin:end]) * 20 > end - begin:
            continue
        found.add(begin)
        for i in range(begin, end):
            op = words[i] >> 26
            if op in (2, 3):
                target = (words[i] & 0x3FFFFFF)
                if (op == 3 or not begin <= target < end) and target < len(words) and target not in found and \
                        detect.valid(words[target]) and not memory.original(target * 4):
                    waiting.append(target)
    return found


def _code_start(memory, index, floor):
    """Goes back from a known function while what is there still looks like code."""
    words = memory.words
    while index - 64 >= floor:
        block = words[index - 64:index]
        longest = run = 0
        for word in block:
            run = 0 if word else run + 1
            longest = max(longest, run)
        if sum(not detect.valid(w) for w in block) > 3 or longest > 8 or memory.original((index - 64) * 4):
            break
        index -= 64
    return index


def functions(memory, entries):
    """[(start, end)] of the code around the entries that is not the main program's."""
    left, floor, result = sorted(_reached(memory, entries)), 0, []
    while left:
        begin = _code_start(memory, left[0], floor)
        known = [i * 4 for i in left]
        words = memory.words[begin:begin + 0x200000]
        part, end = detect.functions(begin * 4, words, memory.word, known)
        result += [(lo, hi) for lo, hi in part if not memory.original(lo)]
        floor = max(end >> 2, left[0] + 1)
        left = [i for i in left if i >= floor]
    return result


def _tables(memory, code):
    """Places outside the code that list addresses in it: the tables of `switch` statements."""
    lo, hi = code[0][0], code[-1][1]
    places = set()
    for start, end in code:
        high = {}
        for i in range(start >> 2, end >> 2):
            word = memory.words[i]
            op, rs, rt, low = word >> 26, word >> 21 & 31, word >> 16 & 31, word & 0xFFFF
            if op == 0x0F:
                high[rt] = low << 16
            elif op == 0 and word & 63 in (0x21, 0x2D):       # addu keeps the upper half
                for source in (rs, rt):
                    if source in high:
                        high[word >> 11 & 31] = high[source]
            elif op in (9, 0x0D, 0x19, 0x23, 0x27) and rs in high:
                places.add((high[rs] | low) if op == 0x0D else high[rs] + (low - 0x10000 if low & 0x8000 else low))
    ranges = []
    for place in sorted(places):
        if place & 3 or not 0 < place < RAM or ranges and place < ranges[-1][1]:
            continue
        end = place
        while end < RAM and end - place < 4096 and not memory.word(end) & 3 and lo <= memory.word(end) < hi:
            end += 4
        if end > place + 4:
            ranges.append((place, end))
    return ranges


def write_program(path, memory, code):
    """An ELF file with the code and what the recompiler has to read besides it."""
    parts = [(lo, hi, True) for lo, hi in _joined(code)]
    parts += [(lo, hi, False) for lo, hi in _joined(_tables(memory, code))
              if not any(a <= lo and hi <= b for a, b, _ in parts)]
    names = b"\0.text\0.rodata\0.shstrtab\0"
    offset = 52 + 32 * len(parts)
    segments, sections, body = b"", bytes(40), b""
    for lo, hi, runs in parts:
        size = hi - lo
        segments += struct.pack("<8I", 1, offset + len(body), lo, lo, size, size, 5 if runs else 4, 16)
        sections += struct.pack("<10I", 1 if runs else 7, 1, 6 if runs else 2, lo, offset + len(body), size, 0, 0, 16, 0)
        body += memory.data[lo:hi] + bytes(-size % 16)
    sections += struct.pack("<10I", 15, 3, 0, 0, offset + len(body), len(names), 0, 0, 1, 0)
    body += names + bytes(-len(names) % 16)
    head = b"\x7fELF" + bytes((1, 1, 1, 0)) + bytes(8) + struct.pack(
        "<HHIIIIIHHHHHH", 2, 8, 1, code[0][0], 52, offset + len(body), 0x20924001, 52, 32, len(parts), 40,
        len(parts) + 2, len(parts) + 1)
    path.write_bytes(head + segments + body + sections)


def _joined(ranges, gap=64):
    """Ranges that touch or nearly touch become one."""
    result = []
    for lo, hi in sorted(ranges):
        if result and lo <= result[-1][1] + gap:
            result[-1][1] = max(result[-1][1], hi)
        else:
            result.append([lo, hi])
    return [tuple(r) for r in result]


class Store:
    """The modules of a project: one folder each, with `module.json` and the program for the recompiler."""

    def __init__(self, folder):
        self.folder = folder
        self.modules = []
        for path in sorted(folder.glob("m*/module.json"), key=lambda p: int(p.parent.name[1:])):
            self.modules.append(json.loads(path.read_text(encoding="utf-8")))

    def path(self, module):
        return self.folder / module["name"] / "program.elf"

    def _save(self, module):
        place = self.folder / module["name"] / "module.json"
        place.parent.mkdir(parents=True, exist_ok=True)
        place.write_text(json.dumps(module), encoding="utf-8")

    def _add(self, module):
        module["name"] = f"m{1 + max((int(m['name'][1:]) for m in self.modules), default=0)}"
        (self.folder / module["name"]).mkdir(parents=True, exist_ok=True)
        self.modules.append(module)
        self._save(module)
        return module

    def learn(self, data, elf, entries):
        """Takes in what a copy of the memory shows. Returns how many functions are new, or got a new entry."""
        memory = Memory(data, elf)
        # Code goes on after a call by itself, so such a place is not an entry.
        entries = {e for e in entries if not memory.original(e) and not _is_call(memory.word(e - 8) or 0)}
        news = 0
        for entry in sorted(entries):
            module, start = self._owner(data, entry)
            if module is None:
                continue
            entries.discard(entry)
            # The port interpreted a place inside a translated function, so that place has to become an entry.
            if entry != start and entry not in module["entries"]:
                module["entries"] = sorted({entry, *module["entries"]})
                self._save(module)
                news += 1
        new = []
        for start, end in functions(memory, entries):
            if self._owner(data, start)[1] != start:
                new.append([start, end, hash_code(data[start:end])])
        if new:
            module = self._add({"functions": new, "program": "",
                                "entries": sorted(e for e in entries if any(s < e < n for s, n, _ in new))})
            write_program(self.path(module), memory, [(s, e) for s, e, _ in new])
        return news + len(new)

    def _owner(self, data, address):
        """The module that has the function at an address, as it is in memory, and the function's start."""
        for module in self.modules:
            for start, end, value in module["functions"]:
                if start <= address < end and hash_code(data[start:end]) == value:
                    return module, start
        return None, None

    def add_program(self, source, relative, listed):
        """Another program of the disc. `listed` is its [(start, end)]."""
        if any(m["program"] == relative for m in self.modules):
            return 0
        elf = Elf(source)
        made = [[s, e, hash_code(elf.read(s, e - s))] for s, e in listed]
        module = self._add({"functions": made, "program": relative, "entries": []})
        self.path(module).write_bytes(elf.data)
        return len(made)


_DECLARED = re.compile(r"\bvoid (\w+_0x[0-9a-f]+)\(uint8_t")
_PLACED = re.compile(r"(?m)^ *g_ps2RecompiledFunctionTable\[(\d+)\] = (\w+); // 0x([0-9a-f]+)$")
_TABLE_BASE = re.compile(r"g_ps2RecompiledFunctionTableBase = 0x([0-9a-f]+)u")
_TABLE_SLOTS = re.compile(r"g_ps2RecompiledFunctionTableSlotCount = (\d+)u")


def port_files(module, output):
    """{file name: text} of a translated module, with names that do not meet those of other modules."""
    name = module["name"]
    texts = {path.name: path.read_text(encoding="utf-8") for path in output.iterdir()}
    own = set()
    for header in ("ps2_recompiled_functions.h", "ps2_recompiled_stubs.h"):
        own |= set(_DECLARED.findall(texts.get(header, "")))
    identifier = re.compile(r"\b[A-Za-z_]\w*_0x[0-9a-f]+\b")
    table = texts.pop("register_functions.cpp")
    result = {}
    for file, text in texts.items():
        text = identifier.sub(lambda m: f"{name}_{m[0]}" if m[0] in own else m[0], text)
        text = re.sub(r'#include [<"](ps2_recompiled_(?:functions|stubs)\.h)[>"]', rf'#include "{name}_\1"', text)
        text = text.replace("PS2_RECOMPILED_FUNCTIONS_H", f"{name.upper()}_RECOMPILED_FUNCTIONS_H")
        result[f"{name}_{file}"] = text
    starts = sorted(f[0] for f in module["functions"])
    ends = {f[0]: f[1] for f in module["functions"]}
    entries = []
    for slot, function, addr in _PLACED.findall(table):
        at = bisect.bisect_right(starts, int(addr, 16)) - 1
        if at >= 0 and int(addr, 16) < ends[starts[at]]:
            entries.append(f"    {{{slot}u, {name}_{function}}},\n")
    functions = "".join(f"    {{0x{s:x}u, 0x{e:x}u, 0x{h:x}ull}},\n" for s, e, h in sorted(module["functions"]))
    base, slots = int(_TABLE_BASE.search(table)[1], 16), int(_TABLE_SLOTS.search(table)[1])
    result[f"{name}_module.cpp"] = f"""#include "ps2_runtime.h"
#include "{name}_ps2_recompiled_functions.h"
#include "{name}_ps2_recompiled_stubs.h"

// {len(starts)} functions that are not in the main program{f", from {module['program']}" if module["program"] else ""}.
namespace {name}
{{
PS2Runtime::RecompiledFunction table[{slots}u] = {{}};
const struct {{ uint32_t slot; PS2Runtime::RecompiledFunction function; }} entries[] = {{
{"".join(entries)}}};
const PS2Runtime::CodeModule::Function functions[] = {{
{functions}}};
const bool added = []
{{
    for (const auto &entry : entries)
        table[entry.slot] = entry.function;
    return PS2Runtime::addCodeModule({{0x{base:x}u, {slots}u, table, functions, {len(starts)}u}});
}}();
}}
"""
    return result
