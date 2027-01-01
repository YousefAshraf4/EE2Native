"""Counts how many functions EE2Native finds in a program without names.

Commercial games have no list of their functions, so finding them decides how much of a game is translated. This takes
programs that do have such a list, removes it, and compares. Run it after `setup`:

    python tests/functions.py demo/demo.elf other.elf ...
"""
import argparse
import re
import struct
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))

from ee2native import engine  # noqa: E402
from ee2native.elf import Elf  # noqa: E402
from ee2native.jobs import Job  # noqa: E402
from ee2native.project import Project  # noqa: E402


def without_names(path, target):
    data = bytearray(Path(path).read_bytes())
    struct.pack_into("<I", data, 0x20, 0)                     # where the section list is
    struct.pack_into("<HHH", data, 0x2E, 0, 0, 0)             # its entry size, its length, and its names
    target.write_bytes(data)


def recompiled(path):
    """What ends up in the C++ code, from the same steps as in a real project."""
    job = Job("test")
    project = Project.create(job, path)
    project.analyze(job)
    project.recompile(job)
    found = {int(m[1], 16) for f in (project.port / "generated").glob("*_0x*.cpp")
             if (m := re.search(r"_0x([0-9a-f]+)\.cpp$", f.name))}
    # Library functions that the engine recognised are replaced, so they have no file.
    config = (project.port / "config.toml").read_text(encoding="utf-8")
    return {f[0] for f in project.program().functions}, \
        found | {int(a, 16) for a in re.findall(r'"[^"@\s]+@0x([0-9A-Fa-f]+)"', config)}


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("programs", nargs="+")
    parser.add_argument("--show", action="store_true", help="list the missed and the wrong ones")
    parser.add_argument("--at-least", type=float, default=0, metavar="PERCENT", help="fail when fewer are found")
    options = parser.parse_args()
    show = options.show
    total = [0] * 5
    for path in options.programs:
        elf = Elf(path)
        true = {s["addr"] for s in elf.symbols if s["kind"] == "func" and s["addr"] & 3 == 0
                and any(lo <= s["addr"] < hi for lo, hi in elf.code_ranges())}
        true = {a for a in true if elf.word(a) or elf.word(a + 4)}
        if not true:
            print(f"{Path(path).stem:30} has no list of its functions, so there is nothing to compare with")
            continue
        with tempfile.TemporaryDirectory() as folder:
            bare = Path(folder) / "bare.elf"
            without_names(path, bare)
            engine.PROJECTS = Path(folder) / "projects"
            read, made = recompiled(bare)
        counts = [len(true), len(true & read), len(read - true), len(true & made), len(made - true)]
        total = [a + b for a, b in zip(total, counts)]
        print(f"{Path(path).stem:30} {counts[0]:5} functions; code page finds {counts[1]:5} and {counts[2]:4} wrong ones; "
              f"recompiler {counts[3]:5} and {counts[4]:4} wrong ones", flush=True)
        if show:
            names = {s["addr"]: s["name"] for s in elf.symbols if s["kind"] == "func"}
            for title, places in (("code page misses", true - read), ("code page adds", read - true),
                                  ("recompiler misses", true - made), ("recompiler adds", made - true)):
                print(f"  {title}: " + ", ".join(f"{a:X} {names.get(a, '')}".strip() for a in sorted(places)[:40]))
    print(f"{'all':30} {total[0]:5} functions; code page finds {total[1]:5} and {total[2]:4} wrong ones; "
          f"recompiler {total[3]:5} and {total[4]:4} wrong ones")
    found = 100 * min(total[1], total[3]) / max(total[0], 1)
    if found < options.at_least:
        sys.exit(f"Only {found:.1f}% of the functions were found.")


if __name__ == "__main__":
    main()
