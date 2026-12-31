"""Reads PS2 disc images (ISO, or raw BIN with 2352-byte sectors) without extra tools."""
import os
import re
import struct

SECTOR = 2048


class DiscError(Exception):
    pass


class Disc:
    """An ISO 9660 image. Raw CD dumps are read through their 2048-byte payload."""

    def __init__(self, path):
        self.path = str(path)
        self.file = open(path, "rb")
        self.raw = None
        for stride, header in ((2048, 0), (2352, 24), (2352, 16)):
            self.file.seek(16 * stride + header)
            block = self.file.read(6)
            if block[1:6] == b"CD001":
                self.raw = (stride, header)
                break
        if self.raw is None:
            self.file.close()
            raise DiscError("This is not a disc image EE2Native can read. Use an .iso, or the .bin of a CD game "
                            "(unpack .chd, .cso, .zip and .7z files first).")
        self.stride, self.header = self.raw
        pvd = self.sector(16)
        self.label = pvd[40:72].decode("ascii", "replace").strip()
        self.root = self._record(pvd, 156)

    def close(self):
        self.file.close()

    def __enter__(self):
        return self

    def __exit__(self, *_):
        self.close()

    def sector(self, lbn):
        self.file.seek(lbn * self.stride + self.header)
        return self.file.read(SECTOR)

    def read(self, lbn, size):
        if self.stride == SECTOR:
            self.file.seek(lbn * SECTOR)
            return self.file.read(size)
        return b"".join(self.sector(lbn + i) for i in range((size + SECTOR - 1) // SECTOR))[:size]

    @staticmethod
    def _record(data, at):
        lbn, = struct.unpack_from("<I", data, at + 2)
        size, = struct.unpack_from("<I", data, at + 10)
        name = data[at + 33:at + 33 + data[at + 32]]
        return {"lbn": lbn, "size": size, "dir": bool(data[at + 25] & 2), "raw": name}

    def _entries(self, directory):
        data = self.read(directory["lbn"], directory["size"])
        at = 0
        while at < len(data):
            length = data[at]
            if length == 0:  # records never cross a sector
                at = (at // SECTOR + 1) * SECTOR
                continue
            if length < 34 or at + length > len(data):
                break
            record = self._record(data, at)
            at += length
            if record["raw"] in (b"\0", b"\1"):
                continue
            name = record["raw"].decode("ascii", "replace").split(";")[0].rstrip(".")
            # A damaged or hostile image must not write outside the target folder.
            name = re.sub(r'[\\/:*?"<>|\x00-\x1f]', "_", name)
            if name in ("", ".", ".."):
                continue
            record["name"] = name
            yield record

    def files(self):
        """Every file as (path, lbn, size), in directory order."""
        seen = set()
        stack = [("", self.root)]
        while stack:
            prefix, directory = stack.pop()
            if directory["lbn"] in seen:
                continue
            seen.add(directory["lbn"])
            for record in self._entries(directory):
                path = prefix + record["name"]
                if record["dir"]:
                    stack.append((path + "/", record))
                else:
                    yield path, record["lbn"], record["size"]

    def extract(self, lbn, size, target):
        os.makedirs(os.path.dirname(target) or ".", exist_ok=True)
        with open(target, "wb") as out:
            left, sectors = size, 0
            while left > 0:
                step = min(left, 512 * SECTOR)
                block = self.read(lbn + sectors, step)
                if not block:
                    raise DiscError(f"The disc image ends early; {os.path.basename(target)} is incomplete.")
                out.write(block)
                left -= len(block)
                sectors += 512

    def to_iso(self, target, progress=None):
        """Writes a plain 2048-byte-sector copy (needed when the source is a raw BIN)."""
        total = os.path.getsize(self.path) // self.stride
        with open(target, "wb") as out:
            for lbn in range(total):
                out.write(self.sector(lbn))
                if progress and lbn % 20000 == 0:
                    progress(lbn, total)


def boot_program(system_cnf):
    """The executable named by SYSTEM.CNF, as a path inside the disc."""
    text = system_cnf.decode("latin-1") if isinstance(system_cnf, bytes) else system_cnf
    match = re.search(r"^\W*BOOT2\s*=\s*cdrom0?:\s*[\\/]*([^;\r\n]+)", text, re.I | re.M)
    if match:
        return match.group(1).strip().replace("\\", "/")
    if re.search(r"^\W*BOOT\s*=", text, re.I | re.M):
        raise DiscError("This is a PlayStation 1 disc. EE2Native ports PlayStation 2 programs.")
    raise DiscError("SYSTEM.CNF does not name a PS2 program (no BOOT2 line).")


REGIONS = {"SLUS": "USA", "SCUS": "USA", "SLES": "Europe", "SCES": "Europe", "SLPS": "Japan", "SLPM": "Japan",
           "SCPS": "Japan", "SLKA": "Korea", "SCKA": "Korea", "SLAJ": "Asia", "SCAJ": "Asia"}


def serial_of(program):
    """SLUS_203.12 -> ("SLUS-20312", "USA"); unknown names give ("", "")."""
    match = re.match(r"^([A-Z]{4})[_-](\d{3})\.?(\d{2})$", os.path.basename(program).upper())
    if not match:
        return "", ""
    return f"{match[1]}-{match[2]}{match[3]}", REGIONS.get(match[1], "")
