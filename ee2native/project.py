"""One game or program: import, analyse, recompile, build, run, fix, export."""
import json
import os
import re
import shutil
import subprocess
import sys
import threading
import time
import zipfile
from pathlib import Path

from . import analysis, bundle, disasm, engine, modules
from .elf import Elf, ElfError
from .iso import Disc, DiscError, boot_program, serial_of
from .jobs import JobError
from .triage import Triage

TEMPLATES = Path(__file__).resolve().parent / "templates"
HOOK = re.compile(r"^\s*EE2N_HOOK\s*\(\s*0x([0-9a-fA-F]+)", re.M)
REPLACE = re.compile(r"^\s*EE2N_REPLACE\s*\(\s*0x([0-9a-fA-F]+)\s*,\s*(\w+)", re.M)
FIX_KINDS = ("ret0", "ret1", "reta0", "bind", "entry")
# Programs built with the free PS2 SDK carry one of these names. Their library code works as it is, so only the
# plain memory and text functions are swapped for the computer's own, which are faster.
_HOMEBREW = ("_ps2sdk_", "fioInit", "__fio", "SifLoadFileInit")
_SWAPPED = {"memcpy", "memset", "memmove", "memcmp", "memchr", "strlen", "strcmp", "strncmp", "strcpy", "strncpy",
            "strchr"}
ANALYSIS = 4                           # raise it when `analyze` finds something new, and projects are analysed again
_programs = {}
_programs_lock = threading.RLock()


def slugify(name):
    return re.sub(r"[^a-z0-9]+", "-", name.lower()).strip("-")[:40] or "game"


def cxx_name(text, fallback="fn"):
    name = re.sub(r"\W", "_", text)
    return name if name and not name[0].isdigit() else f"{fallback}_{name}"


def _keep_own_library(config):
    """The recompiler's settings, with fewer of the program's functions replaced by built-in ones."""
    config = re.sub(r'^\s*"([^"@\s]+)@0x[0-9A-Fa-f]+",?[ \t]*\r?\n',
                    lambda line: line[0] if line[1] in _SWAPPED else "", config, flags=re.M)
    return re.sub(r"(?m)^patch_cache = .*$", lambda line: line[0] + "\nstub_known_names = false", config)


def existing(path):
    """The file or folder that the user named."""
    path = Path(os.path.expanduser(str(path).strip().strip('"'))).resolve()
    if not path.exists():
        raise JobError(f"There is nothing at {path}.")
    return path


def write_if_changed(path, text):
    path = Path(path)
    data = text.encode("utf-8")
    if path.is_file() and path.read_bytes() == data:
        return False
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(data)
    return True


def list_projects():
    found = []
    if engine.PROJECTS.is_dir():
        for folder in engine.PROJECTS.iterdir():
            if (folder / "project.json").is_file():
                try:
                    found.append(Project(folder.name))
                except (JobError, ValueError):
                    continue
    return sorted(found, key=lambda p: -p.data.get("opened", 0))


class Project:
    whole_disc = True                  # the website only takes the programs: nothing runs there

    def __init__(self, slug):
        if not re.fullmatch(r"[a-z0-9][a-z0-9-]*", slug or ""):
            raise JobError("That is not a project name.")
        self.slug = slug
        self.dir = engine.PROJECTS / slug
        self.file = self.dir / "project.json"
        if not self.file.is_file():
            raise JobError(f"There is no project called “{slug}”.")
        self.data = json.loads(self.file.read_text(encoding="utf-8"))
        self.port = self.dir / "port"
        self.cache = self.dir / "cache"

    # ---- storage -----------------------------------------------------------------------------

    def save(self):
        part = self.file.with_suffix(".part")
        part.write_text(json.dumps(self.data, indent=2, ensure_ascii=False), encoding="utf-8")
        os.replace(part, self.file)

    @property
    def elf_path(self):
        return self.dir / self.data["program"]

    @property
    def image(self):
        """The disc image, when there is one."""
        path = self.data.get("image")
        if not path:
            return None
        path = Path(path) if os.path.isabs(path) else self.dir / path
        return path if path.is_file() else None

    @property
    def exe(self):
        return self.port / "bin" / (self.slug + (".exe" if os.name == "nt" else ""))

    def renames(self):
        return {int(k, 16): v for k, v in self.data.get("names", {}).items()}

    def summary(self):
        generated = self.port / "generated" / "register_functions.cpp"
        return {
            "slug": self.slug, "name": self.data["name"], "serial": self.data.get("serial", ""),
            "region": self.data.get("region", ""), "program": os.path.basename(self.data["program"]),
            "crc": self.data.get("crc", ""), "source": self.data.get("source", ""), "folder": str(self.dir),
            "steps": {"analyzed": (self.cache / "analysis.json").is_file(), "recompiled": generated.is_file(),
                      "built": self.exe.is_file(), "picture": self.data.get("last", {}).get("picture", 0)},
            "last": self.data.get("last", {}), "fixes": self.data.get("fixes", []),
            "patches": self.data.get("patches", []), "functions": self.data.get("functions", 0),
            "candidates": self.data.get("candidates", []), "partial": self.data.get("partial", False),
        }

    # ---- import ------------------------------------------------------------------------------

    @staticmethod
    def create(job, source, name=""):
        source = existing(source)
        job.say("Reading the source")
        given = name.strip()
        name = given or (bundle.name_of(source) if bundle.is_bundle(source) else
                         re.sub(r"[_]+", " ", source.stem if source.is_file() else source.name))
        slug, number = slugify(name), 2
        while (engine.PROJECTS / slug).exists():
            slug, number = f"{slugify(name)}-{number}", number + 1
        folder = engine.PROJECTS / slug
        disc = folder / "disc"
        data = {"name": name, "source": str(source), "created": time.time(), "opened": time.time(), "names": {},
                "notes": {}, "fixes": [], "patches": []}
        disc.mkdir(parents=True)
        try:
            if source.is_dir():
                Project._import_folder(job, source, disc, data)
            else:
                with open(source, "rb") as handle:
                    magic = handle.read(4)
                if magic == b"\x7fELF":
                    shutil.copyfile(source, disc / source.name)
                    data["program"] = f"disc/{source.name}"
                elif bundle.is_bundle(source):
                    data.update(bundle.load(source, folder), **({"name": name} if given else {}))
                else:
                    Project._import_disc(job, source, folder, disc, data)
            elf = Elf(folder / data["program"])
        except (DiscError, ElfError, JobError, OSError) as error:
            shutil.rmtree(folder, ignore_errors=True)
            raise JobError(str(error)) from error
        except BaseException:
            shutil.rmtree(folder, ignore_errors=True)
            raise
        data["crc"] = f"{elf.crc32:08X}"
        data["serial"], data["region"] = serial_of(data["program"])
        (folder / "project.json").write_text(json.dumps(data, indent=2, ensure_ascii=False), encoding="utf-8")
        project = Project(slug)
        job.project = slug
        job.log(f"Main program: {os.path.basename(data['program'])}" +
                (f" ({data['serial']}, {data['region']})" if data["serial"] else ""))
        return project

    @staticmethod
    def _import_disc(job, source, folder, disc, data):
        with Disc(source) as image:
            files = list(image.files())
            table = {path.upper(): (path, lbn, size) for path, lbn, size in files}
            if "SYSTEM.CNF" not in table:
                raise DiscError("There is no SYSTEM.CNF on this disc, so it is not a PlayStation 2 game disc.")
            _, lbn, size = table["SYSTEM.CNF"]
            boot = boot_program(image.read(lbn, size))
            if boot.upper() not in table:
                raise DiscError(f"SYSTEM.CNF names {boot}, but that file is not on the disc.")
            if not Project.whole_disc:
                files = [f for f in files if f[0].upper() == "SYSTEM.CNF" or image.read(f[1], 4) == b"\x7fELF"]
                data["partial"] = len(files) < len(table)
            total = sum(size for _, _, size in files)
            free = shutil.disk_usage(folder).free
            converted = Project.whole_disc and image.stride != 2048
            needed = total + (os.path.getsize(source) if converted else 0)
            if needed + (1 << 30) > free:
                raise DiscError(f"Not enough disk space: this disc needs {needed / 1e9:.1f} GB and {free / 1e9:.1f} GB "
                                "is free.")
            job.say(f"Copying {len(files)} files from the disc ({total / 1e6:.0f} MB)")
            done, shown = 0, time.time()
            for path, lbn, size in files:
                job.check()
                image.extract(lbn, size, str(disc / path))
                done += size
                if time.time() - shown > 2:
                    shown = time.time()
                    job.log(f"{done * 100 // max(total, 1)}%  {path}")
            data["program"] = f"disc/{table[boot.upper()][0]}"
            if image.stride == 2048:
                data["image"] = str(source)
            elif converted:
                job.say("Converting the raw disc image")
                image.to_iso(folder / "disc.iso", lambda at, of: (job.check(), job.log(f"{at * 100 // of}%")))
                data["image"] = "disc.iso"

    @staticmethod
    def _import_folder(job, source, disc, data):
        cnf = next((p for p in source.iterdir() if p.name.upper() == "SYSTEM.CNF"), None)
        if cnf:
            boot = boot_program(cnf.read_bytes())
        else:
            programs = [p for p in source.iterdir() if p.is_file() and _is_elf(p)]
            if len(programs) != 1:
                raise JobError("This folder has no SYSTEM.CNF. Choose the disc image or the program file itself.")
            boot = programs[0].name
        job.say("Copying the folder")
        if Project.whole_disc:
            shutil.copytree(source, disc, dirs_exist_ok=True)
        else:
            files = [p for p in source.rglob("*") if p.is_file()]
            taken = [p for p in files if p == cnf or _is_elf(p)]
            for path in taken:
                target = disc / path.relative_to(source)
                target.parent.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(path, target)
            data["partial"] = len(taken) < len(files)
        path = disc
        for part in boot.split("/"):
            path = next((p for p in path.iterdir() if p.name.upper() == part.upper()), None) if path.is_dir() else None
            if path is None:
                raise JobError(f"SYSTEM.CNF names {boot}, but that file is not in the folder.")
        data["program"] = path.relative_to(disc.parent).as_posix()

    # ---- analysis ----------------------------------------------------------------------------

    def analyze(self, job):
        config = self.port / "engine.toml"
        self.port.mkdir(parents=True, exist_ok=True)
        engine.refresh(job)
        job.say("Scanning the program for library functions")
        elf = Elf(self.elf_path)
        given = {int(a, 16): n[0] for a, n in self.data.get("map", {}).items()}
        command = [engine.find_tool("ps2_analyzer"), self.elf_path, config]
        first = analysis.analyze(elf, given, job.log)
        if not first["has_symbols"]:
            write_if_changed(self.port / "found.csv", _function_list(first["functions"]))
            command.append(f"--functions={(self.port / 'found.csv').as_posix()}")
        lines = []
        job.run(command, cwd=self.port, quiet=True,
                on_line=lambda text: lines.append(text) or False, fail=None)
        if not config.is_file():
            job.log("\n".join(lines[-30:]))
            raise JobError("The recompiler could not analyse this program. The lines above say why.")
        text = config.read_text(encoding="utf-8")
        known = {}
        for name, addr in re.findall(r'"([^"@\s]+)@0x([0-9A-Fa-f]+)"', text):
            known.setdefault(int(addr, 16), name)
        known.update(given)
        if any(symbol["name"].startswith(_HOMEBREW) for symbol in elf.symbols):
            config.write_text(_keep_own_library(text), encoding="utf-8")
        result = first
        starts = {f[0]: f for f in result["functions"]}
        if set(known) <= set(starts):
            for addr, name in known.items():
                if starts[addr][2].startswith("sub_"):
                    starts[addr][2] = name
        else:                                                 # the scan knows functions that the search did not find
            result = analysis.analyze(elf, known)
        self.cache.mkdir(exist_ok=True)
        (self.cache / "analysis.json").write_text(json.dumps(result), encoding="utf-8")
        with _programs_lock:
            _programs.pop(self.slug, None)
        self.data["functions"] = len(result["functions"])
        self.data["analysis"] = ANALYSIS
        self.data["candidates"] = self._other_programs()
        self.save()
        named = sum(1 for f in result["functions"] if not f[2].startswith("sub_"))
        job.log(f"{len(result['functions'])} functions, {named} with a known name, {len(result['strings'])} texts.")
        if not result["has_symbols"] and len(self.data["candidates"]):
            job.log("Other programs on the disc: " + ", ".join(self.data["candidates"][:8]))

    def _other_programs(self):
        """More executables on the disc; some games only use the first one as a launcher."""
        found = []
        for path in (self.dir / "disc").rglob("*"):
            if len(found) >= 50:
                break
            if path.is_file() and path != self.elf_path and path.stat().st_size > 50_000 and _is_elf(path):
                try:
                    Elf(path)
                except (ElfError, OSError):
                    continue
                found.append(path.relative_to(self.dir).as_posix())
        return sorted(found)

    def use_program(self, relative):
        if relative not in self.data.get("candidates", []):
            raise JobError("That program is not on this disc.")
        self.data["program"] = relative
        self.data["crc"] = f"{Elf(self.elf_path).crc32:08X}"
        self.data.update(names={}, notes={}, fixes=[], patches=[], map={}, last={})
        self.save()
        for path in (self.cache, self.port / "generated", self.port / "output"):
            shutil.rmtree(path, ignore_errors=True)
        with _programs_lock:
            _programs.pop(self.slug, None)

    def program(self):
        """Analysis results, kept in memory between requests."""
        path = self.cache / "analysis.json"
        if not path.is_file():
            raise JobError("Analyse this program first.")
        stamp = path.stat().st_mtime_ns
        with _programs_lock:
            held = _programs.get(self.slug)
            if not held or held[0] != stamp:
                result = json.loads(path.read_text(encoding="utf-8"))
                held = _programs[self.slug] = (stamp, analysis.Program(Elf(self.elf_path), result))
            held[1].renames = self.renames()
            return held[1]

    # ---- names, notes, function maps -----------------------------------------------------------

    def rename(self, addr, name):
        name = name.strip()
        if name and not re.fullmatch(r"[A-Za-z_]\w{0,120}", name):
            raise JobError("Use letters, digits and _ in a name, and start with a letter.")
        if name and any(a != addr and n == name for a, n in self.renames().items()):
            raise JobError(f"Another function is already called {name}.")
        names = self.data.setdefault("names", {})
        if name:
            names[f"{addr:08X}"] = name
        else:
            names.pop(f"{addr:08X}", None)
        self.save()

    def note(self, addr, text):
        notes = self.data.setdefault("notes", {})
        if text.strip():
            notes[f"{addr:08X}"] = text.strip()[:4000]
        else:
            notes.pop(f"{addr:08X}", None)
        self.save()

    def import_map(self, path):
        """Function list from Ghidra: name,start,end,size."""
        path = Path(os.path.expanduser(str(path).strip().strip('"')))
        if not path.is_file():
            raise JobError(f"There is no file at {path}.")
        found = {}
        for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
            parts = [p.strip().strip('"') for p in line.split(",")]
            if len(parts) < 3:
                continue
            try:
                start, end = int(parts[1], 0), int(parts[2], 0)
            except ValueError:
                continue
            if start & 3 == 0 and end > start:
                found[f"{start:08X}"] = [cxx_name(parts[0], "sub"), f"{end:08X}"]
        if not found:
            raise JobError("No functions found. The file needs lines like name,0x100000,0x100040,64, which "
                           "the Ghidra script ExportPS2Functions.java in the engine folder writes.")
        self.data["map"] = found
        self.save()
        return len(found)

    # ---- fixes and patches ---------------------------------------------------------------------

    def add_fix(self, kind, addr, handler="", note=""):
        if kind not in FIX_KINDS:
            raise JobError("Unknown kind of fix.")
        if kind == "bind" and not re.fullmatch(r"\w+", handler):
            raise JobError("Name the PS2 library function, for example sceCdRead.")
        program = self.program()
        if not program.in_code(addr):
            raise JobError(f"0x{addr:08X} is not in the program's code.")
        fixes = [f for f in self.data["fixes"] if not (f["addr"] == addr and (f["kind"] == "entry") == (kind == "entry"))]
        fixes.append({"kind": kind, "addr": addr, "handler": handler, "note": note, "on": True})
        self.data["fixes"] = fixes
        self.save()
        self.write_live_files()

    def remove_fix(self, kind, addr):
        self.data["fixes"] = [f for f in self.data["fixes"] if not (f["addr"] == addr and f["kind"] == kind)]
        self.save()
        self.write_live_files()

    def add_patch(self, addr, value, size=4, when="boot", note=""):
        if size not in (1, 2, 4) or when not in ("boot", "frame"):
            raise JobError("That is not a patch EE2Native can apply.")
        if not 0 <= addr < 0x02000000:
            raise JobError("Patches must be inside the PS2's 32 MB of memory.")
        in_code = self.program().in_code(addr & ~3)
        if in_code and size != 4:
            raise JobError("Patches to code change whole instructions (4 bytes).")
        patches = [p for p in self.data["patches"] if p["addr"] != addr]
        patches.append({"addr": addr, "value": value & (1 << size * 8) - 1, "size": size, "when": when, "note": note,
                        "code": in_code})
        self.data["patches"] = sorted(patches, key=lambda p: p["addr"])
        self.save()
        self.write_live_files()
        return in_code

    def remove_patch(self, addr):
        self.data["patches"] = [p for p in self.data["patches"] if p["addr"] != addr]
        self.save()
        self.write_live_files()

    def import_pnach(self, path):
        """PCSX2 patch files: patch=<when>,EE,<address>,<type>,<value>."""
        path = Path(os.path.expanduser(str(path).strip().strip('"')))
        if not path.is_file():
            raise JobError(f"There is no file at {path}.")
        added, skipped, section = 0, 0, ""
        for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
            line = line.split("//")[0].strip()
            if line.startswith("[") and line.endswith("]"):
                section = line[1:-1]
            match = re.match(r"patch\s*=\s*(\d)\s*,\s*EE\s*,\s*([0-9a-fA-F]+)\s*,\s*(\w+)\s*,\s*([0-9a-fA-F]+)", line, re.I)
            if not match:
                skipped += line.lower().startswith("patch")
                continue
            when, addr, kind, value = "boot" if match[1] == "0" else "frame", int(match[2], 16), match[3].lower(), \
                int(match[4], 16)
            size = {"byte": 1, "short": 2, "word": 4}.get(kind)
            if kind == "extended" and addr >> 28 in (0, 1, 2):
                size = (1, 2, 4)[addr >> 28]
                addr &= 0x0FFFFFFF
            if not size or addr >= 0x02000000:
                skipped += 1
                continue
            try:
                self.add_patch(addr, value, size, when, section)
                added += 1
            except JobError:
                skipped += 1
        if not added:
            raise JobError("No patch in this file can be used.")
        return added, skipped

    def write_live_files(self):
        """Fixes that work without recompiling: the port reads these when it starts."""
        fixes = ["# <handler> <address>, written by EE2Native"]
        for fix in self.data["fixes"]:
            if fix["kind"] != "entry" and fix.get("on", True):
                fixes.append(f"{fix['handler'] if fix['kind'] == 'bind' else fix['kind']} 0x{fix['addr']:08X}")
        memory = ["# <boot|frame> <size> <address> <value>, written by EE2Native"]
        for patch in self.data["patches"]:
            if not patch.get("code"):
                memory.append(f"{patch['when']} {patch['size']} 0x{patch['addr']:08X} 0x{patch['value']:X}")
        folder = self.port / "bin"
        write_if_changed(folder / "fixes.txt", "\n".join(fixes) + "\n")
        write_if_changed(folder / "memory.txt", "\n".join(memory) + "\n")

    # ---- recompile and build -------------------------------------------------------------------

    def recompile(self, job):
        program = self.program()
        config = self.port / "engine.toml"
        if not config.is_file():
            raise JobError("Analyse this program first.")
        engine.refresh(job)
        job.say("Translating the program to C++")
        text = config.read_text(encoding="utf-8")
        output = self.port / "output"
        listed = program.functions
        mapped = self.data.get("map", {})
        if mapped:
            listed = [(int(start, 16), int(end, 16), name) for start, (name, end) in mapped.items()]
        elif program.has_symbols:
            # Assembly functions often have no size; the next function ends them.
            sized = {s["addr"] for s in program.elf.symbols if s["kind"] == "func" and s["size"]}
            listed = [f for f in listed if f[0] not in sized and not f[2].startswith("sub_")]
        map_path = ""
        if listed:
            write_if_changed(self.port / "functions.csv", _function_list(listed))
            map_path = (self.port / "functions.csv").as_posix()
        quote = json.dumps
        text = re.sub(r'(?m)^ghidra_output = .*$', lambda _: f"ghidra_output = {quote(map_path)}", text)
        text = re.sub(r'(?m)^output = .*$', lambda _: f"output = {quote(output.as_posix() + '/')}", text)
        entries = "".join(f'  "ee2n_entry@0x{f["addr"]:08X}",\n' for f in self.data["fixes"] if f["kind"] == "entry")
        text = re.sub(r"(?m)^entry_points = \[\n", lambda m: m[0] + entries, text)
        codes = "".join(f'  {{ address = "0x{p["addr"]:x}", value = "0x{p["value"]:x}" }},\n'
                        for p in self.data["patches"] if p.get("code"))
        if codes:
            if re.search(r"(?m)^instructions = \[\n", text):
                text = re.sub(r"(?m)^instructions = \[\n", lambda m: m[0] + codes, text)
            else:
                text += f"\n[patches]\ninstructions = [\n{codes}]\n"
        write_if_changed(self.port / "config.toml", text)
        shutil.rmtree(output, ignore_errors=True)
        output.mkdir()
        warnings = []

        def note(line):
            if "[warning]" in line:
                warnings.append(line)
                return False
            return None
        job.run([engine.find_tool("ps2_recomp"), self.port / "config.toml"], cwd=self.port, quiet=True, on_line=note,
                fail="The recompiler could not translate this program. The lines above say why.")
        (self.port / "recompile-warnings.txt").write_text("\n".join(warnings), encoding="utf-8")
        if not (output / "register_functions.cpp").is_file():
            raise JobError("The recompiler produced no code for this program.")
        job.log(f"{sum(1 for _ in output.glob('*.cpp'))} C++ files, {len(warnings)} notes in recompile-warnings.txt")
        for module in self.modules().modules:
            self._translate_module(job, module)
        self.sync_generated(job)

    # ---- code outside the main program ---------------------------------------------------------

    def modules(self):
        return modules.Store(self.dir / "modules")

    def _translate_module(self, job, module):
        """The same steps as for the main program, for code that the game loads."""
        store = self.modules()
        program, folder = store.path(module), store.folder / module["name"]
        config, output = folder / "engine.toml", folder / "output"
        tools = [engine.find_tool(name) for name in ("ps2_analyzer", "ps2_recomp")]
        stamp = json.dumps([module, [tool.stat().st_mtime_ns for tool in tools]])
        if (folder / "done.json").is_file() and (folder / "done.json").read_text(encoding="utf-8") == stamp:
            return
        what = module["program"] or f"the code at 0x{module['functions'][0][0]:08X}"
        job.say(f"Translating {what}")
        listed = folder / "functions.csv"
        listed.write_text(_function_list([(s, e, f"sub_{s:08X}") for s, e, _ in module["functions"]]), encoding="utf-8")
        config.unlink(missing_ok=True)
        job.run([tools[0], program, config, f"--functions={listed.as_posix()}"], cwd=folder, quiet=True,
                on_line=lambda text: False, fail="The recompiler could not analyse this code.")
        text = config.read_text(encoding="utf-8")
        text = re.sub(r"(?m)^ghidra_output = .*$", lambda _: f"ghidra_output = {json.dumps(listed.as_posix())}", text)
        text = re.sub(r"(?m)^output = .*$", lambda _: f"output = {json.dumps(output.as_posix() + '/')}", text)
        if any(symbol["name"].startswith(_HOMEBREW) for symbol in Elf(program).symbols):
            text = _keep_own_library(text)
        entries = "".join(f'  "ee2n_entry@0x{addr:08X}",\n' for addr in module["entries"])
        text = re.sub(r"(?m)^entry_points = \[\n", lambda m: m[0] + entries, text)
        config.write_text(text, encoding="utf-8")
        shutil.rmtree(output, ignore_errors=True)
        output.mkdir()
        job.run([tools[1], config], cwd=folder, quiet=True, on_line=lambda text: None if "[error]" in text else False,
                fail=f"The recompiler could not translate {what}. The lines above say why.")
        (folder / "done.json").write_text(stamp, encoding="utf-8")

    def _learn_modules(self, job, found, programs):
        """Keeps the code that the game loaded in the last run. `found` is [(address, number of the memory copy)], and
        `programs` are the files of the other programs that it loaded. True if the port is not built with all of it."""
        new, copies = 0, self.cache / "copies"
        store = self.modules()
        elf = self.program().elf
        for path in map(Path, programs):
            if path.is_file() and path.resolve() != self.elf_path.resolve() and self.dir.resolve() in path.resolve().parents:
                name = path.resolve().relative_to(self.dir.resolve()).as_posix()
                if not any(m["program"] == name for m in store.modules):
                    new += store.add_program(path, name, [f[:2] for f in analysis.analyze(Elf(path), {})["functions"]])
        for path in sorted(copies.glob("*.bin"), key=lambda p: int(p.stem)):
            entries = {addr for addr, copy in found if copy == int(path.stem)}
            if entries and path.stat().st_size == modules.RAM:
                new += store.learn(path.read_bytes(), elf, entries)
        shutil.rmtree(copies, ignore_errors=True)
        if new:
            job.log(f"The game loaded code while it ran. {new} functions of it are ready to be translated.")
        built = self.exe.stat().st_mtime_ns
        return new or sum((store.folder / m["name"] / "module.json").stat().st_mtime_ns > built for m in store.modules)

    def _hooks(self):
        found = set()
        for path in (self.port / "src").rglob("*.cpp"):
            found |= {int(a, 16) for a in HOOK.findall(_without_comments(path.read_text(encoding="utf-8", errors="replace")))}
        return found

    def sync_generated(self, job=None):
        """Copies translated code into the port, carrying names and hooks; unchanged files keep their date."""
        output, target = self.port / "output", self.port / "generated"
        if not output.is_dir():
            return
        target.mkdir(parents=True, exist_ok=True)
        names = {f"{a:08X}": n for a, n in self.renames().items()}
        hooks = {f"{a:x}": a for a in self._hooks()}
        unused = set(hooks)
        # sub_00101630_0x101630 -> updatePlayer_0x101630
        identifier = re.compile(r"\bsub_([0-9A-F]{8})(?=_0x)")
        place = re.compile(r"(?m)^( *)// 0x([0-9a-f]+): 0x")
        keep = set()
        for path in output.iterdir():
            text = path.read_text(encoding="utf-8")
            name = path.name
            if names:
                text = identifier.sub(lambda m: names.get(m[1], m[0]), text)
                name = identifier.sub(lambda m: names.get(m[1], m[0]), name)
            if hooks and path.suffix == ".cpp" and path.name != "register_functions.cpp":
                def insert(match):
                    if match[2] not in hooks:
                        return match[0]
                    unused.discard(match[2])
                    return f"{match[1]}ee2n::callHook(0x{match[2]}u, rdram, ctx, runtime);\n{match[0]}"
                hooked = place.sub(insert, text)
                if hooked != text:
                    text = '#include "ee2n.h"\n' + hooked
            keep.add(name)
            write_if_changed(target / name, text)
        store = self.modules()
        for module in store.modules:
            made = store.folder / module["name"] / "output"
            if (made / "register_functions.cpp").is_file():
                for name, text in modules.port_files(module, made).items():
                    keep.add(name)
                    write_if_changed(target / name, text)
        for path in target.iterdir():
            if path.name not in keep:
                path.unlink()
        if job:
            for address in sorted(unused):
                job.log(f"WARNING: no translated instruction at 0x{address}; the hook there never runs.")

    def write_port(self):
        title = self.data["name"].replace("\\", "").replace('"', "'")
        for path in (TEMPLATES / "support").iterdir():
            write_if_changed(self.port / "support" / path.name, path.read_text(encoding="utf-8"))
        main = self.port / "src" / "main.cpp"
        if not main.is_file():
            write_if_changed(main, (TEMPLATES / "main.cpp").read_text(encoding="utf-8").replace("@TITLE@", title))
        cmake = self.port / "port.cmake"
        if not cmake.is_file():
            write_if_changed(cmake, (TEMPLATES / "port.cmake").read_text(encoding="utf-8")
                             .replace("@PORT_NAME@", self.slug))
        self.write_live_files()

    def build(self, job):
        if not (self.port / "output" / "register_functions.cpp").is_file():
            raise JobError("Recompile this program first.")
        self.write_port()
        self.sync_generated(job)
        host = engine.HOME / "port-host"
        write_if_changed(host / "CMakeLists.txt", (TEMPLATES / "HostCMakeLists.txt").read_text(encoding="utf-8"))
        first = not (engine.PORT_BUILD / "CMakeCache.txt").is_file()
        job.say("Building the PC program" + (" (the first build also compiles the PS2 runtime)" if first else ""))
        engine.cmake_configure(job, host, engine.PORT_BUILD, [
            *engine.cmake_options(), f"-DEE2N_ENGINE_DIR={engine.ENGINE.as_posix()}",
            f"-DEE2N_PORT_DIR={self.port.as_posix()}", "-DPS2X_ENABLE_AGRESSIVE_LOGS=OFF", "-DPS2X_ENABLE_LTO=OFF"],
            "CMake could not prepare the build. The lines above say why.")
        job.run(["cmake", "--build", engine.PORT_BUILD, "--config", "Release", "--parallel", "--target", self.slug],
                fail="The port did not compile. Look for “error” in the lines above.")
        if not self.exe.is_file():
            raise JobError(f"The build ended without {self.exe.name}.")
        job.log(f"Built {self.exe} ({self.exe.stat().st_size / 1e6:.1f} MB)")

    def translate(self, job):
        if (self.data.get("analysis") != ANALYSIS or not (self.cache / "analysis.json").is_file()
                or not (self.port / "engine.toml").is_file()):
            self.analyze(job)
        self.recompile(job)

    def make(self, job):
        """From whatever state the project is in to a built program."""
        self.translate(job)
        self.build(job)

    # ---- run and fix ---------------------------------------------------------------------------

    def _stub_address(self, name):
        text = (self.port / "engine.toml").read_text(encoding="utf-8")
        match = re.search(rf'"{re.escape(name)}@0x([0-9A-Fa-f]+)"', text)
        return int(match[1], 16) if match else None

    def run(self, job, seconds=None, autoplay=False):
        if not self.exe.is_file():
            raise JobError("Build the port first.")
        if self.data.get("partial"):
            raise JobError("This project has only the program of the game. Add the disc first, so that the port finds "
                           "its other files.")
        self.write_live_files()
        self.cache.mkdir(exist_ok=True)
        snapshot = self.cache / "screen.png"
        snapshot.unlink(missing_ok=True)
        triage = job.triage = Triage(self.program(), self._stub_address)
        copies = self.cache / "copies"                        # of the memory, when the game loads more code
        shutil.rmtree(copies, ignore_errors=True)
        copies.mkdir()
        env = {"EE2N_REPORT": "1", "EE2N_SNAPSHOT": str(snapshot), "EE2N_MEMORY_COPIES": str(copies)}
        if autoplay:
            env["EE2N_AUTOPLAY"] = "1"
        command = [self.exe, self.elf_path] + ([self.image] if self.image else [])
        try:
            code = job.run(command, cwd=self.exe.parent, env=env, fail=None, on_line=triage.line, timeout=seconds)
            if not job.timed_out:
                triage.exit_code = code
        finally:
            triage.new_code = self._learn_modules(job, triage.loaded, triage.programs)
            report = triage.report()
            self.data = json.loads(self.file.read_text(encoding="utf-8"))
            self.data["last"] = {**report, "when": time.time()}
            self.save()
        state = ("a picture appeared" if report["picture"] == 2 else
                 "the screen stayed one colour" if report["picture"] == 1 else "no picture yet")
        job.log(f"Result: {state}, {len(report['problems'])} problem(s) found.")
        for problem in report["problems"]:
            job.log(f" - {problem['title']}")
        return report

    def autofix(self, job, rounds=12, seconds=20):
        """Runs the port unattended, applies the fixes that are safe to try, and repeats."""
        best, trial = None, None
        for number in range(1, rounds + 1):
            job.say(f"Test run {number} of at most {rounds}")
            report = self.run(job, seconds=seconds, autoplay=True)
            rank = (report["picture"], len([p for p in report["problems"] if p["kind"] == "missing"]) == 0)
            stuck = next((p for p in report["problems"] if p["kind"] == "stall"), None)
            place = stuck["title"] if stuck else ""
            if trial and place == trial["place"] and rank <= trial["rank"]:
                job.log(f"Skipping {self.program().name(trial['addr'])} did not help, so it runs again.")
                self.remove_fix("ret0", trial["addr"])
                trial["tried"].add(trial["addr"])
                tried = trial["tried"]
            else:
                tried = set()
            trial = None
            if best is None or rank > best:
                best = rank
            entries = [f for p in report["problems"] if p["auto"] for f in p["fixes"] if f["kind"] == "entry"]
            known = {f["addr"] for f in self.data["fixes"] if f["kind"] == "entry"}
            new = [f for f in entries if f["addr"] not in known]
            if new:
                for fix in new:
                    self.add_fix("entry", fix["addr"], note="found by a test run")
                job.log(f"Adding {len(new)} entry point(s) and building again.")
                self.recompile(job)
                self.build(job)
                continue
            if any(p["kind"] == "overlay" and p["auto"] for p in report["problems"]):
                job.log("Translating the code that the game loaded, and building again.")
                self.recompile(job)
                self.build(job)
                continue
            if report["picture"] == 2:
                job.log("The port shows a picture. Play it to look for the next problem.")
                return report
            fix = next((f for f in (stuck or {}).get("fixes", []) if f["addr"] not in tried), None)
            if not fix:
                stub = next((p for p in report["problems"] if p["kind"] == "stub" and p["fixes"]), None)
                if stub:
                    self.add_fix("ret0", stub["fixes"][0]["addr"], note="not supported, skipped by a test run")
                    job.log(f"Skipping: {stub['title']}")
                    continue
                job.log("No further fix can be tried automatically. The Problems page has what is left.")
                return report
            self.add_fix("ret0", fix["addr"], note="skipped by a test run")
            job.log(f"Trying: {fix['label']}")
            trial = {"addr": fix["addr"], "place": place, "rank": rank, "tried": tried}
        job.log("Stopped after the last round. Run it again to go on.")
        return self.data["last"]

    # ---- your own code -------------------------------------------------------------------------

    def sources(self):
        base = self.port / "src"
        if not base.is_dir():
            return []
        result = []
        for path in sorted(base.rglob("*.cpp")):
            text = _without_comments(path.read_text(encoding="utf-8", errors="replace"))
            result.append({"path": path.relative_to(base).as_posix(),
                           "replaces": [int(a, 16) for a, _ in REPLACE.findall(text)],
                           "hooks": [int(a, 16) for a in HOOK.findall(text)]})
        return result

    def source_path(self, relative):
        base = (self.port / "src").resolve()
        path = (base / relative).resolve()
        if base not in path.parents or path.suffix not in (".cpp", ".h"):
            raise JobError("That file is not part of the port's source.")
        return path

    def replace_function(self, addr, hook=False):
        """Creates a C++ file that takes over a function, with the decompiled code as a starting point."""
        self.write_port()
        program = self.program()
        function = program.function_at(addr)
        if not function:
            raise JobError(f"There is no function at 0x{addr:08X}.")
        for source in self.sources():
            if addr in (source["hooks"] if hook else source["replaces"]):
                return source["path"]
        name = cxx_name(program.name(function[0]))
        if hook:
            path = f"hooks/hook_{addr:08X}.cpp"
            body = (f"// Runs just before the instruction at 0x{addr:08X} in {name}.\n#include \"ee2n.h\"\n\n"
                    f"EE2N_HOOK(0x{addr:08X}, hook_{addr:08X})\n{{\n"
                    "    // ctx->r and ctx->f are the PS2's registers. ee2n.h explains the helpers.\n}\n")
        else:
            try:
                code = self.decompile(function[0])
            except JobError as error:
                code = str(error)
            code = "\n".join("//   " + line for line in code.replace("*/", "* /").splitlines())
            path = f"replacements/{name}.cpp"
            body = (f"// Your version of {name} (0x{function[0]:08X}).\n#include \"ee2n.h\"\n\n"
                    f"EE2N_REPLACE(0x{function[0]:08X}, {name})\n{{\n"
                    f"    // Until you write your own code, the game's function runs.\n"
                    f"    return {name}_original(rdram, ctx, runtime);\n}}\n\n"
                    f"// The decompiled original, to work from:\n//\n{code}\n")
        write_if_changed(self.source_path(path), body)
        return path

    # ---- reading code --------------------------------------------------------------------------

    def decompile(self, addr):
        program = self.program()
        function = program.function_at(addr)
        if not function:
            raise JobError(f"There is no function at 0x{addr:08X}.")
        return next((text for _, text in self._decompile_many([function], timeout=60)),
                    "This function is too large or unusual for the decompiler. The Assembly and C++ views still show it.")

    def _decompile_many(self, functions, timeout=None):
        """Yields (address, C code)."""
        if not disasm.available():
            raise JobError("Run setup first: the disassembler is not installed yet.")
        program = self.program()
        process = subprocess.Popen([sys.executable, str(Path(__file__).with_name("m2c_worker.py")),
                                    str(engine.M2C_DIR)], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                   stderr=subprocess.DEVNULL, text=True, encoding="utf-8")
        timer = threading.Timer(timeout, process.kill) if timeout else None
        if timer:
            timer.start()

        def feed():
            try:
                for start, end in functions:
                    source = disasm.assembly(program, start, end, for_decompiler=True)
                    process.stdin.write(json.dumps({"addr": start, "asm": source}) + "\n")
                process.stdin.close()
            except (OSError, ValueError):
                pass
        threading.Thread(target=feed, daemon=True).start()
        try:
            for line in process.stdout:
                item = json.loads(line)
                yield item["addr"], item["c"]
        finally:
            if timer:
                timer.cancel()
            process.kill()
            process.wait()

    def decompile_all(self, job):
        for _ in self.decompile_steps(job):
            job.check()
        return self.dir / "decompiled"

    def decompile_steps(self, job):
        """The work of `decompile_all`, one function at a time."""
        program = self.program()
        job.say(f"Decompiling {len(program.functions)} functions")
        shown, results = time.time(), {}
        functions = [(s, e) for s, e, _ in program.functions]
        for start, text in self._decompile_many(functions):
            results[start] = text
            if time.time() - shown > 2:
                shown = time.time()
                job.log(f"{len(results)} of {len(functions)}")
            yield
        folder = self.dir / "decompiled"
        shutil.rmtree(folder, ignore_errors=True)
        clean = 0
        for start, end in functions:
            text = results.get(start, "")
            clean += bool(text) and "M2C_ERROR" not in text and "Decompilation failure" not in text
            name = cxx_name(program.name(start))
            region = f"{start >> 16:04X}"
            note = self.data.get("notes", {}).get(f"{start:08X}", "")
            head = f"// {name}, 0x{start:08X} to 0x{end:08X}\n" + "".join(f"// {n}\n" for n in note.splitlines())
            write_if_changed(folder / "c" / region / f"{start:08X}_{name}.c", head + (text or "// No result.\n"))
            write_if_changed(folder / "asm" / region / f"{start:08X}_{name}.s", disasm.assembly(program, start, end))
        macros = engine.M2C_DIR / "m2c_macros.h"
        if macros.is_file():
            shutil.copyfile(macros, folder / "c" / "m2c_macros.h")
        job.log(f"{clean} of {len(functions)} functions decompiled cleanly.")
        job.log(f"Files are in {folder}")

    def generated_code(self, addr):
        program = self.program()
        function = program.function_at(addr)
        folder = self.port / "generated"
        if not function or not folder.is_dir():
            raise JobError("Recompile the program to see its C++ translation.")
        path = next(folder.glob(f"*_0x{function[0]:x}.cpp"), None)
        if not path:
            raise JobError("This function has no file of its own: the recompiler uses a built-in version or joined it "
                           "to a neighbour.")
        return path.read_text(encoding="utf-8")

    # ---- export --------------------------------------------------------------------------------

    def export(self, job, with_disc=False):
        if not self.exe.is_file():
            raise JobError("Build the port first.")
        job.say("Packing the port")
        self.write_live_files()
        name = f"{self.slug}-{'windows' if os.name == 'nt' else 'macos' if sys.platform == 'darwin' else 'linux'}"
        folder = self.dir / "export" / name
        shutil.rmtree(folder, ignore_errors=True)
        folder.mkdir(parents=True)
        for path in self.exe.parent.iterdir():
            if path.is_file() and path.suffix.lower() in ("", ".exe", ".dll", ".txt"):
                shutil.copy2(path, folder / path.name)
        program = os.path.relpath(self.elf_path, self.dir / "disc").replace(os.sep, "/")
        if with_disc:
            job.log("Copying the disc files")
            shutil.copytree(self.dir / "disc", folder / "disc", dirs_exist_ok=True)
        else:
            (folder / "disc").mkdir()
        if os.name == "nt":
            backslash = program.replace("/", "\\")
            (folder / "Play.bat").write_text(
                f'@echo off\r\ncd /d "%~dp0"\r\nif not exist "disc\\{backslash}" (echo Copy the files of your disc into '
                f'the disc folder first. & pause & exit /b 1)\r\nstart "" "{self.exe.name}" "disc\\{backslash}"\r\n',
                encoding="ascii", errors="replace")
        else:
            script = folder / "play.sh"
            script.write_text(
                f'#!/bin/sh\ncd "$(dirname "$0")" || exit 1\nif [ ! -f "disc/{program}" ]; then\n'
                f'  echo "Copy the files of your disc into the disc folder first."; exit 1\nfi\n'
                f'exec "./{self.exe.name}" "disc/{program}"\n', encoding="utf-8")
            script.chmod(0o755)
        (folder / "README.txt").write_text(
            f"{self.data['name']}\nMade with EE2Native and PS2Recomp.\n\n"
            + ("" if with_disc else "Copy all files of your own disc into the disc folder.\n")
            + f"Start {'Play.bat' if os.name == 'nt' else './play.sh'}.\n\n"
            "F11 is full screen, F1 opens the debugger. Arrow keys and WASD move, X is Cross, C is Circle, Z is\n"
            "Square, V is Triangle, Q and E are L1 and R1, Enter is Start. L2, R2 and Select are 1, 3 and Right\n"
            "Shift in most games, and Left Shift, Right Shift and Tab in others. Game controllers work too.\n\n"
            "This program contains code translated from the game. Unless you own the rights to the game, keep it\n"
            "for yourself.\n", encoding="utf-8")
        if with_disc:
            job.log(f"Ready: {folder}")
            return folder
        archive = folder.with_suffix(".zip")
        with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED) as out:
            for path in sorted(folder.rglob("*")):
                out.write(path, Path(name) / path.relative_to(folder))
        job.log(f"Ready: {archive} ({archive.stat().st_size / 1e6:.1f} MB)")
        return archive

    def delete(self):
        shutil.rmtree(self.dir)
        with _programs_lock:
            _programs.pop(self.slug, None)


def _function_list(functions):
    """The list that the engine's tools read."""
    return "Name,Start,End,Size\n" + "".join(f"{name},0x{start:08X},0x{end:08X},{end - start}\n"
                                             for start, end, name in functions)


def _is_elf(path):
    try:
        with open(path, "rb") as handle:
            return handle.read(4) == b"\x7fELF"
    except OSError:
        return False


def _without_comments(text):
    return re.sub(r"/\*.*?\*/|//[^\n]*", "", text, flags=re.S)
