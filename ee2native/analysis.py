"""Finds functions, calls, text and data references in a PS2 program."""
import bisect
import re
import struct
from array import array

GP_REG = 28


def _signed(value):
    return value - 0x10000 if value & 0x8000 else value


def _code(elf):
    for lo, hi in elf.code_ranges():
        raw = elf.read(lo, hi - lo)
        words = array("I")
        words.frombytes(raw[:len(raw) & ~3])
        if struct.pack("=I", 1) != struct.pack("<I", 1):
            words.byteswap()
        yield lo, words


_BAD_PRIMARY = {0x13, 0x1D}          # opcodes the R5900 does not have
_BRANCH = {4, 5, 6, 7, 20, 21, 22, 23}


def _has_delay_slot(word):
    op = word >> 26
    return (op == 0 and word & 63 in (8, 9)) or (op == 1 and word >> 16 & 31 not in (0x18, 0x19)) or \
        2 <= op <= 7 or 20 <= op <= 23 or (op in (16, 17, 18) and word >> 21 & 31 == 8)


def _plausible(words, start, end):
    """False for data that sits between functions."""
    bad = total = 0
    for i in range(start, end):
        word = words[i]
        total += 1
        op = word >> 26
        if op in _BAD_PRIMARY or (op == 0 and (word & 63) in (1, 5, 0x15, 0x1D, 0x1E, 0x1F, 0x35, 0x37, 0x39, 0x3D)):
            bad += 1
    return total > 0 and bad * 20 <= total


def _reads_like_text(value):
    common = sum(c.isalnum() or c in " ._-/:%\\" for c in value)
    letters = sum(c.isalpha() for c in value)
    return len(value) >= 5 and common >= 0.85 * len(value) and letters >= 0.5 * len(value)


def analyze(elf, known=None, progress=None):
    """known: {address: name} from an engine scan, Ghidra or the user."""
    known = known or {}
    names, sizes, starts, calls = {}, {}, set(), {}
    for symbol in elf.symbols:
        if symbol["kind"] == "func" and symbol["addr"] & 3 == 0:
            starts.add(symbol["addr"])
            if symbol["name"] and (symbol["addr"] not in names or names[symbol["addr"]].startswith("_")):
                names[symbol["addr"]] = symbol["name"]
            sizes[symbol["addr"]] = max(symbol["size"], sizes.get(symbol["addr"], 0))
    has_symbols = len(starts) > 20
    starts.add(elf.entry)
    names.setdefault(elf.entry, "_start")
    data_names = {s["addr"]: s["name"] for s in elf.symbols if s["kind"] == "data" and s["name"]}

    code = list(_code(elf))
    ranges = [(lo, lo + len(words) * 4) for lo, words in code]

    def in_code(addr):
        return addr & 3 == 0 and any(lo <= addr < hi for lo, hi in ranges)

    gp = next((s["addr"] for s in elf.symbols if s["name"] == "_gp"), None)
    refs = {}                         # data address -> [instruction address]
    for lo, words in code:
        if progress:
            progress(f"Reading code at 0x{lo:08X} ({len(words) * 4 // 1024} KB)")
        upper = {}
        for i, word in enumerate(words):
            op = word >> 26
            if op == 3:                                       # jal
                target = (lo & 0xF0000000) | (word & 0x3FFFFFF) << 2
                if in_code(target):
                    calls.setdefault(target, []).append(lo + i * 4)
                    if not has_symbols:
                        starts.add(target)
            elif op == 0x0F:                                  # lui
                upper[word >> 16 & 31] = ((word & 0xFFFF) << 16, i)
            elif op in (8, 9, 0x0D) or op >= 0x20 or op in (0x1A, 0x1B, 0x1E, 0x1F):
                rs, rt = word >> 21 & 31, word >> 16 & 31
                low = word & 0xFFFF
                held = upper.get(rs)
                if held and i - held[1] < 64:
                    addr = (held[0] | low) if op == 0x0D else (held[0] + _signed(low)) & 0xFFFFFFFF
                    if elf.loaded(addr):
                        refs.setdefault(addr, []).append(lo + i * 4)
                    if rt == rs and op in (8, 9, 0x0D):
                        upper.pop(rs, None)
                elif op in (8, 9, 0x0D):
                    upper.pop(rt, None)
                if gp is None and op in (8, 9) and rt == GP_REG and held:
                    gp = (held[0] + _signed(low)) & 0xFFFFFFFF

    # Functions nobody calls directly (callbacks, virtual methods): the code after a return that
    # no earlier branch of the same function jumps past.
    if not has_symbols:
        for lo, words in code:
            sorted_starts = sorted(s for s in starts if lo <= s < lo + len(words) * 4)
            boundaries = {(s - lo) >> 2 for s in sorted_starts}
            i, reach, begin = 0, 0, 0
            count = len(words)
            if words and words[0]:
                starts.add(lo)
            while i < count:
                word = words[i]
                if i in boundaries and i > begin:
                    begin, reach = i, i
                op = word >> 26
                if op in _BRANCH or (op == 1 and (word >> 16 & 31) in (0, 1, 2, 3, 16, 17, 18, 19)) or \
                        (op in (16, 17, 18) and word >> 21 & 31 == 8):
                    reach = max(reach, i + 1 + _signed(word & 0xFFFF))
                elif op == 2:                                 # j inside the function
                    target = (((lo & 0xF0000000) | (word & 0x3FFFFFF) << 2) - lo) >> 2
                    if begin <= target < begin + 0x4000 and target > i:
                        nearest = bisect.bisect_right(sorted_starts, lo + target * 4)
                        if nearest == 0 or sorted_starts[nearest - 1] <= lo + i * 4:
                            reach = max(reach, target)
                if word == 0x03E00008 and i + 1 >= reach:     # jr $ra ends the function
                    j = i + 2
                    while j < count and words[j] == 0:
                        j += 1
                    if j < count and j not in boundaries:
                        end = j
                        while end < count and end - j < 64 and words[end] != 0x03E00008:
                            end += 1
                        if _plausible(words, j, min(end + 1, count)):
                            starts.add(lo + j * 4)
                    begin = reach = i = j
                    continue
                i += 1

    for addr, name in known.items():
        if in_code(addr):
            starts.add(addr)
            names.setdefault(addr, name)

    ordered = sorted(s for s in starts if in_code(s))
    functions = []
    for index, start in enumerate(ordered):
        hi = next(h for l, h in ranges if l <= start < h)
        end = min(ordered[index + 1], hi) if index + 1 < len(ordered) else hi
        if sizes.get(start):
            end = min(end, start + (sizes[start] + 3 & ~3))
        else:
            while end - 4 > start and elf.word(end - 4) == 0:
                end -= 4
            if _has_delay_slot(elf.word(end - 4)):            # a nop there still belongs to it
                end += 4
        functions.append([start, end, names.get(start, f"sub_{start:08X}")])

    # Pointers to functions in data, and text.
    code_starts = set(ordered)
    pointers = {}
    text = []
    for segment in elf.segments:
        base = segment["addr"]
        raw = elf.data[segment["offset"]:segment["offset"] + segment["filesz"]]
        for match in re.finditer(rb"[\x20-\x7e\t\r\n]{4,}\x00", raw):
            addr = base + match.start()
            if in_code(addr & ~3) and addr not in refs:
                continue
            if addr & 3 and addr not in refs and match.start() and raw[match.start() - 1] != 0:
                # Text rarely starts mid-word unless something points at it.
                addr = addr + 3 & ~3
            value = elf.cstring(addr, 400)
            if value and len(value) >= 4 and (addr in refs or _reads_like_text(value)):
                text.append([addr, value])
        aligned = -base & 3
        usable = raw[aligned:aligned + (len(raw) - aligned & ~3)]
        for i, (value,) in enumerate(struct.iter_unpack("<I", usable)):
            if value in code_starts:
                at = base + aligned + i * 4
                if not in_code(at):
                    pointers.setdefault(value, []).append(at)
    seen = set()
    text = [t for t in text if not (t[0] in seen or seen.add(t[0]))]
    return {
        "entry": elf.entry, "gp": gp, "has_symbols": has_symbols, "ranges": ranges,
        "functions": functions, "calls": calls, "refs": {a: r[:40] for a, r in refs.items()},
        "pointers": pointers, "strings": text, "data_names": data_names,
    }


class Program:
    """Analysis results with the lookups the rest of the tool needs."""

    def __init__(self, elf, result, renames=None):
        self.elf = elf
        self.entry, self.gp = result["entry"], result["gp"]
        self.has_symbols = result["has_symbols"]
        self.functions = [tuple(f) for f in result["functions"]]
        self.starts = [f[0] for f in self.functions]
        self.calls = {int(k): v for k, v in result["calls"].items()}
        self.refs = {int(k): v for k, v in result["refs"].items()}
        self.pointers = {int(k): v for k, v in result["pointers"].items()}
        self.strings = [tuple(s) for s in result["strings"]]
        self.string_at = dict(self.strings)
        self.data_names = {int(k): v for k, v in result["data_names"].items()}
        self.ranges = [tuple(r) for r in result["ranges"]]
        self.base_names = {f[0]: f[2] for f in self.functions}
        self.renames = renames if renames is not None else {}

    def name(self, addr):
        return self.renames.get(addr) or self.base_names.get(addr) or f"sub_{addr:08X}"

    def address(self, text):
        """The address someone means by a function name or a hexadecimal number; None when it is neither."""
        for start in self.starts:
            if self.name(start) == text:
                return start
        try:
            return int(text, 16)
        except ValueError:
            return None

    def function_at(self, addr):
        """(start, end) of the function that holds this address."""
        index = bisect.bisect_right(self.starts, addr) - 1
        if index < 0:
            return None
        start, end, _ = self.functions[index]
        limit = self.functions[index + 1][0] if index + 1 < len(self.functions) else end + 64
        return (start, end) if addr < max(end, min(limit, end + 64)) else None

    def describe(self, addr):
        found = self.function_at(addr)
        if not found:
            return f"0x{addr:08X}"
        offset = addr - found[0]
        return self.name(found[0]) + (f"+0x{offset:X}" if offset else "")

    def callers(self, addr):
        result = {}
        for site in self.calls.get(addr, []):
            found = self.function_at(site)
            if found:
                result.setdefault(found[0], []).append(site)
        return result

    def in_code(self, addr):
        return addr & 3 == 0 and any(lo <= addr < hi for lo, hi in self.ranges)
