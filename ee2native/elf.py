"""Minimal reader for 32-bit little-endian MIPS executables (PS2 ELF files)."""
import struct
import zlib


class ElfError(Exception):
    pass


class Elf:
    def __init__(self, path):
        with open(path, "rb") as handle:
            self.data = data = handle.read()
        if data[:4] != b"\x7fELF":
            raise ElfError("This file is not a PS2 executable (no ELF header).")
        if len(data) < 52 or data[4] != 1 or data[5] != 1:
            raise ElfError("This ELF file is not 32-bit little-endian, so it is not a PS2 program.")
        kind, machine, _, self.entry, phoff, shoff, self.flags, _, phsize, phnum, shsize, shnum, shstr = \
            struct.unpack_from("<HHIIIIIHHHHHH", data, 16)
        if machine != 8:
            raise ElfError("This ELF file is for another processor, not the PS2's.")
        if kind != 2:
            raise ElfError("This ELF file is a module, not a main program.")
        self.crc32 = zlib.crc32(data) & 0xFFFFFFFF
        self.segments = []
        for i in range(phnum):
            p_type, off, vaddr, _, filesz, memsz, flags, _ = struct.unpack_from("<8I", data, phoff + i * phsize)
            if p_type == 1 and memsz:
                self.segments.append({"addr": vaddr, "offset": off, "filesz": min(filesz, max(0, len(data) - off)),
                                      "memsz": memsz, "exec": bool(flags & 1)})
        if not self.segments:
            raise ElfError("The program has nothing to load (it may be packed or damaged).")
        self.sections = []
        if shoff and shnum and shoff + shnum * shsize <= len(data):
            raw = [struct.unpack_from("<10I", data, shoff + i * shsize) for i in range(shnum)]
            names = raw[shstr][4] if shstr < shnum else 0
            for name, s_type, flags, addr, off, size, link, _, _, entsize in raw:
                self.sections.append({"name": self._string(names + name) if names else "", "type": s_type,
                                      "flags": flags, "addr": addr, "offset": off, "size": size, "link": link,
                                      "entsize": entsize})
        self.symbols = self._read_symbols()

    def _string(self, at):
        end = self.data.find(b"\0", at)
        return self.data[at:end].decode("utf-8", "replace") if end >= 0 else ""

    def _read_symbols(self):
        symbols = []
        for section in self.sections:
            if section["type"] != 2 or section["link"] >= len(self.sections):
                continue
            strings = self.sections[section["link"]]["offset"]
            for at in range(section["offset"], section["offset"] + section["size"] - 15, 16):
                name, value, size, info, _, shndx = struct.unpack_from("<IIIBBH", self.data, at)
                kind = info & 15
                if name and shndx and kind in (0, 1, 2):
                    symbols.append({"name": self._string(strings + name), "addr": value, "size": size,
                                    "kind": ("", "data", "func")[kind]})
        return symbols

    def code_ranges(self):
        """Address ranges that hold main-processor code."""
        ranges = [(s["addr"], s["addr"] + s["size"]) for s in self.sections
                  if s["type"] == 1 and s["flags"] & 4 and s["size"] >= 4 and s["addr"]
                  and not s["name"].startswith((".vutext", ".DVP"))]
        if not ranges:
            ranges = [(s["addr"], s["addr"] + s["filesz"]) for s in self.segments if s["exec"]] or \
                     [(s["addr"], s["addr"] + s["filesz"]) for s in self.segments]
        return sorted((lo + 3 & ~3, hi & ~3) for lo, hi in ranges)

    def starters(self):
        """Functions that run before or after the program, from the tables that list them."""
        for section in self.sections:
            if section["name"] in (".ctors", ".dtors", ".preinit_array", ".init_array", ".fini_array"):
                for addr in range(section["addr"], section["addr"] + section["size"] - 3, 4):
                    target = self.word(addr) or 0
                    if target & 3 == 0 and any(lo <= target < hi for lo, hi in self.code_ranges()):
                        yield target

    def offset(self, addr):
        for segment in self.segments:
            if segment["addr"] <= addr < segment["addr"] + segment["filesz"]:
                return segment["offset"] + addr - segment["addr"]
        return None

    def loaded(self, addr):
        return any(s["addr"] <= addr < s["addr"] + s["memsz"] for s in self.segments)

    def read(self, addr, size):
        at = self.offset(addr)
        if at is None:
            return b""
        for segment in self.segments:
            if segment["addr"] <= addr < segment["addr"] + segment["filesz"]:
                size = min(size, segment["addr"] + segment["filesz"] - addr)
        return self.data[at:at + size]

    def word(self, addr):
        raw = self.read(addr, 4)
        return struct.unpack("<I", raw)[0] if len(raw) == 4 else None

    def cstring(self, addr, limit=200):
        raw = self.read(addr, limit).split(b"\0")[0]
        if len(raw) < 1 or not all(32 <= c < 127 or c in (9, 10, 13) for c in raw):
            return None
        return raw.decode("ascii")
