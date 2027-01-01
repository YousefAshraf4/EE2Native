"""A project as one file, to move it between the website and a computer."""
import json
import re
import shutil
import zipfile
from pathlib import Path, PurePosixPath

from .elf import Elf, ElfError
from .iso import DiscError
from .jobs import JobError

NAME = "project.json"
# What opening a file takes from it. The translated and decompiled code in it is only for reading.
_TAKEN = ("disc/", "port/src/")
_LIMIT = 1 << 30


def is_bundle(path):
    try:
        with zipfile.ZipFile(path) as file:
            return NAME in file.namelist()
    except (OSError, zipfile.BadZipFile):
        return False


def name_of(path):
    with zipfile.ZipFile(path) as file:
        try:
            return str(json.loads(file.read(NAME).decode("utf-8"))["name"])
        except (KeyError, TypeError, ValueError) as error:
            raise JobError("This project file is damaged, or another program made it.") from error


def save(project, path):
    """Everything that is needed to go on elsewhere, and the code to read, but not the disc's other files."""
    data = {k: v for k, v in project.data.items() if k not in ("source", "image", "opened", "analysis", "last")}
    disc = project.dir / "disc"
    programs = {project.elf_path, *(project.dir / c for c in data.get("candidates", []))}
    everything = {p for p in disc.rglob("*") if p.is_file()}
    settings = {p for p in everything if p.parent == disc and p.name.upper() == "SYSTEM.CNF"}
    data["partial"] = bool(data.get("partial") or everything - programs - settings)
    parts = [(p, p.relative_to(project.dir).as_posix()) for p in sorted((programs & everything) | settings)]
    for folder, name in ((project.port / "src", "port/src"), (project.port / "generated", "code/cpp"),
                         (project.dir / "decompiled", "code")):
        parts += [(p, f"{name}/{p.relative_to(folder).as_posix()}") for p in sorted(folder.rglob("*")) if p.is_file()]
    with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED, compresslevel=5) as out:
        out.writestr(NAME, json.dumps(data, indent=2, ensure_ascii=False))
        for source, name in parts:
            out.write(source, name)


def load(path, folder):
    """Unpacks into a new project folder. Returns the project's data."""
    wrong = JobError("This project file is damaged, or another program made it.")
    try:
        with zipfile.ZipFile(path) as file:
            data = json.loads(file.read(NAME).decode("utf-8"))
            if not isinstance(data, dict) or not isinstance(data.get("name"), str):
                raise wrong
            total = 0
            for item in file.infolist():
                name = PurePosixPath(item.filename)
                if item.is_dir() or not item.filename.startswith(_TAKEN):
                    continue
                if ".." in name.parts or re.search(r'[\\:*?"<>|\x00-\x1f]', item.filename):
                    raise wrong
                total += item.file_size
                if total > _LIMIT:
                    raise wrong
                target = folder / name
                target.parent.mkdir(parents=True, exist_ok=True)
                with file.open(item) as source, open(target, "wb") as out:
                    shutil.copyfileobj(source, out)
    except (OSError, KeyError, ValueError, zipfile.BadZipFile) as error:
        raise wrong from error
    return _checked(data, folder, wrong)


def _checked(data, folder, wrong):
    """The project's data, with only the parts that EE2Native itself writes, in the form that it writes them."""
    def number(value, limit=1 << 32):
        if not isinstance(value, int) or not 0 <= value < limit:
            raise wrong
        return value

    def text(value):
        if not isinstance(value, str):
            raise wrong
        return value

    def program(value):
        path = (folder / text(value)).resolve()
        if (folder / "disc").resolve() not in path.parents or not path.is_file():
            raise wrong
        return value

    def address(value):
        if not re.fullmatch(r"[0-9A-F]{8}", value):
            raise wrong
        return value

    def name(value, pattern=r"[A-Za-z_]\w*"):
        if not re.fullmatch(pattern, text(value)):
            raise wrong
        return value
    try:
        fixes = [{"kind": name(f["kind"]), "addr": number(f["addr"]), "handler": name(f["handler"], r"\w*"),
                  "note": text(f["note"]), "on": bool(f.get("on", True))} for f in data.get("fixes", [])]
        patches = [{"addr": number(p["addr"], 1 << 25), "value": number(p["value"]), "size": number(p["size"], 5),
                    "when": name(p["when"], "boot|frame"), "note": text(p["note"]), "code": bool(p.get("code"))}
                   for p in data.get("patches", [])]
        return {"name": data["name"].strip()[:200] or "Game", "program": program(data["program"]), "names":
                {address(k): name(v) for k, v in data.get("names", {}).items()},
                "notes": {address(k): text(v) for k, v in data.get("notes", {}).items()},
                "map": {address(k): [name(v[0]), address(v[1])] for k, v in data.get("map", {}).items()},
                "fixes": fixes, "patches": patches, "partial": bool(data.get("partial"))}
    except (KeyError, IndexError, TypeError, AttributeError) as error:
        raise wrong from error


def add_disc(project, job, source):
    """Gives the files of the disc to a project that came without them."""
    from .project import Project, existing
    source, folder = existing(source), project.dir / "disc-new"
    shutil.rmtree(folder, ignore_errors=True)
    (folder / "disc").mkdir(parents=True)
    data = {}
    try:
        job.say("Reading the disc")
        if source.is_dir():
            Project._import_folder(job, source, folder / "disc", data)
        else:
            Project._import_disc(job, source, folder, folder / "disc", data)
        wanted = Elf(project.elf_path).crc32
        try:
            same = Elf(folder / project.data["program"]).crc32 == wanted
        except (ElfError, OSError):
            same = False
        if not same:
            raise JobError(f"This is another disc, or another version of the game: its {project.elf_path.name} is not "
                           "the one of this project.")
        shutil.rmtree(project.dir / "disc")
        (folder / "disc").rename(project.dir / "disc")
        if (folder / "disc.iso").is_file():
            (folder / "disc.iso").replace(project.dir / "disc.iso")
        if data.get("image"):
            project.data["image"] = data["image"]
        project.data.update(source=str(source), partial=False)
        project.data.pop("analysis", None)                    # the disc may have more programs to choose from
        project.save()
    except DiscError as error:
        raise JobError(str(error)) from error
    finally:
        shutil.rmtree(folder, ignore_errors=True)
