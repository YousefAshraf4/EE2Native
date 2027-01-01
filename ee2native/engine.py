"""Builds the recompilation engine in ../engine and installs the m2c decompiler and rabbitizer."""
import hashlib
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

from .jobs import JobError

ROOT = Path(__file__).resolve().parent
HOME = Path(os.environ.get("EE2N_HOME") or ROOT.parent / "workspace").resolve()

# Versions EE2Native was tested with.
M2C = ("https://github.com/matt-kempster/m2c.git", "c632946b8cfbe8fce442b522dba92dfa72f1f317")
RABBITIZER = "rabbitizer==1.16.2"

ENGINE = ROOT.parent / "engine"
M2C_DIR = HOME / "m2c"
PYLIB = HOME / "pylib"
DEPS = HOME / "deps"
TOOLS_BUILD = HOME / "build-tools"
PORT_BUILD = HOME / "build-ports"
PROJECTS = HOME / "projects"

if PYLIB.is_dir():
    sys.path.insert(0, str(PYLIB))


def _exe(name):
    return name + (".exe" if os.name == "nt" else "")


def find_tool(name):
    """A built engine program; multi-configuration generators add a Release folder."""
    for path in TOOLS_BUILD.rglob(_exe(name)):
        if path.is_file():
            return path
    return None


def _tool_sources():
    """A short text that changes with the source of the recompiler."""
    total = hashlib.sha256()
    for part in ("ps2xAnalyzer", "ps2xRecomp"):
        for path in sorted((ENGINE / part).rglob("*")):
            if path.suffix in (".cpp", ".h", ".inc", ".json", ".txt"):
                total.update(path.relative_to(ENGINE).as_posix().encode())
                total.update(path.read_bytes())
    return total.hexdigest()


def _build_tools(job):
    cmake_configure(job, ENGINE, TOOLS_BUILD, [*cmake_options(), "-DPS2X_BUILD_RUNTIME=OFF"],
                    "CMake could not prepare the recompiler. The lines above say why.")
    job.run(["cmake", "--build", TOOLS_BUILD, "--config", "Release", "--parallel", "--target", "ps2_analyzer",
             "ps2_recomp"], fail="The recompiler did not compile. The lines above say why.")
    (TOOLS_BUILD / "ee2n-sources.txt").write_text(_tool_sources(), encoding="utf-8")


def refresh(job):
    """Builds the recompiler again when EE2Native was updated since."""
    if not find_tool("ps2_analyzer") or not find_tool("ps2_recomp"):
        raise JobError("Run setup first: the recompiler is not built yet.")
    stamp = TOOLS_BUILD / "ee2n-sources.txt"
    if not stamp.is_file() or stamp.read_text(encoding="utf-8") != _tool_sources():
        job.say("Building the recompiler again, because EE2Native was updated")
        _build_tools(job)


def _version(command):
    try:
        out = subprocess.run(command, capture_output=True, text=True, timeout=20, check=False)
        match = re.search(r"(\d+)\.(\d+)", out.stdout + out.stderr)
        return (int(match[1]), int(match[2])) if match and out.returncode == 0 else None
    except (OSError, subprocess.TimeoutExpired):
        return None


def _visual_studio():
    base = os.environ.get("ProgramFiles(x86)", r"C:\Program Files (x86)")
    where = Path(base) / "Microsoft Visual Studio" / "Installer" / "vswhere.exe"
    if not where.is_file():
        return False
    try:
        out = subprocess.run([str(where), "-latest", "-products", "*", "-requires",
                              "Microsoft.VisualStudio.Component.VC.Tools.x86.x64", "-property", "installationPath"],
                             capture_output=True, text=True, timeout=20, check=False)
        return bool(out.stdout.strip())
    except (OSError, subprocess.TimeoutExpired):
        return False


def _linux_install(packages):
    names = {
        "apt-get": ("sudo apt install", {
            "git": "git", "cmake": "cmake", "compiler": "g++", "ninja": "ninja-build",
            "window": "libgl-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev",
            "video": "pkg-config libavcodec-dev libavformat-dev libavutil-dev libswresample-dev libswscale-dev"}),
        "dnf": ("sudo dnf install", {
            "git": "git", "cmake": "cmake", "compiler": "gcc-c++", "ninja": "ninja-build",
            "window": "mesa-libGL-devel libX11-devel libXrandr-devel libXinerama-devel libXcursor-devel libXi-devel",
            "video": "pkgconf ffmpeg-free-devel"}),
        "pacman": ("sudo pacman -S", {
            "git": "git", "cmake": "cmake", "compiler": "gcc", "ninja": "ninja",
            "window": "mesa libx11 libxrandr libxinerama libxcursor libxi", "video": "pkgconf ffmpeg"}),
    }
    for manager, (command, table) in names.items():
        if shutil.which(manager):
            return f"{command} " + " ".join(table[p] for p in packages)
    return ""


def has_video():
    """FFmpeg development files; only Linux and macOS need their own."""
    if os.name == "nt":
        return True
    if not shutil.which("pkg-config"):
        return False
    return subprocess.run(["pkg-config", "--exists", "libavcodec", "libavformat", "libavutil", "libswresample",
                           "libswscale"], check=False).returncode == 0


def check():
    """What this computer has, as a list for the setup screen."""
    items = []

    def add(key, name, ok, why, required=True, hint=""):
        items.append({"key": key, "name": name, "ok": bool(ok), "required": required, "why": why, "hint": hint})

    windows, mac = os.name == "nt", sys.platform == "darwin"
    add("git", "Git", shutil.which("git"), "Downloads the decompiler and the libraries the engine uses.",
        hint="winget install Git.Git" if windows else "")
    cmake = _version(["cmake", "--version"])
    add("cmake", "CMake 3.21 or newer", cmake and cmake >= (3, 21), "Builds the engine and your ports.",
        hint="winget install Kitware.CMake" if windows else "")
    if windows:
        add("compiler", "Visual Studio C++ build tools", shutil.which("cl") or _visual_studio(),
            "Compiles the ports.", hint='winget install Microsoft.VisualStudio.2022.BuildTools --override '
            '"--wait --passive --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended"')
    else:
        add("compiler", "C++ compiler", shutil.which("c++") or shutil.which("g++") or shutil.which("clang++"),
            "Compiles the ports.", hint="xcode-select --install" if mac else "")
    pip = subprocess.run([sys.executable, "-m", "pip", "--version"], capture_output=True, check=False).returncode == 0
    add("pip", "pip for Python", pip or (PYLIB / "rabbitizer").is_dir(), "Installs the disassembler.",
        hint="" if windows or mac else "sudo apt install python3-pip")
    if not windows:
        add("ninja", "Ninja", shutil.which("ninja"), "Makes builds faster.", required=False,
            hint="brew install ninja" if mac else "")
    if not windows and not mac:
        add("window", "Window and graphics headers",
            all(Path(f"/usr/include/{h}").is_file() for h in ("GL/gl.h", "X11/Xlib.h", "X11/extensions/Xrandr.h")),
            "Lets a port open its window.")
        add("video", "FFmpeg headers", has_video(), "Plays the game's films. Ports work without them.", required=False)
        for item in items:
            if not item["ok"] and not item["hint"]:
                item["hint"] = _linux_install([item["key"]])
    elif mac:
        add("video", "FFmpeg", has_video(), "Plays the game's films. Ports work without it.", required=False,
            hint="brew install ffmpeg pkg-config")
    return items


def status():
    try:
        import rabbitizer  # noqa: F401
        disassembler = True
    except ImportError:
        disassembler = False
    return {
        "home": str(HOME),
        "disassembler": disassembler,
        "decompiler": (M2C_DIR / "m2c" / "main.py").is_file(),
        "engine": (ENGINE / "CMakeLists.txt").is_file(),
        "tools": bool(find_tool("ps2_analyzer") and find_tool("ps2_recomp")),
    }


def ready():
    state = status()
    return all(state[k] for k in ("disassembler", "decompiler", "engine", "tools"))


def _fetch(job, url, commit, folder, name):
    have = ""
    if (folder / ".git").is_dir():
        have = subprocess.run(["git", "-C", str(folder), "rev-parse", "HEAD"], capture_output=True, text=True,
                              check=False).stdout.strip()
        if have == commit:
            job.log(f"{name} is already here.")
            return
    else:
        folder.mkdir(parents=True, exist_ok=True)
        job.run(["git", "init", "--quiet", folder], fail=f"Git could not prepare {folder}.")
    job.run(["git", "-C", folder, "fetch", "--depth", "1", url, commit],
            fail=f"Could not download {name}. Check the internet connection and try again.")
    job.run(["git", "-C", folder, "-c", "advice.detachedHead=false", "checkout", "--quiet", "FETCH_HEAD"],
            fail=f"{name} could not be updated: files in {folder} were changed by hand.")


def cmake_options():
    # Downloaded libraries stay as they are: a later build must work without a network.
    options = ["-DCMAKE_BUILD_TYPE=Release", f"-DFETCHCONTENT_BASE_DIR={DEPS.as_posix()}",
               "-DFETCHCONTENT_UPDATES_DISCONNECTED=ON",
               "-DPS2X_BUILD_TEST=OFF", "-DPS2X_BUILD_STUDIO=OFF"]
    if shutil.which("ninja") and (os.name != "nt" or shutil.which("cl")):
        options += ["-G", "Ninja"]
    if shutil.which("ccache") and os.name != "nt":
        options += ["-DCMAKE_C_COMPILER_LAUNCHER=ccache", "-DCMAKE_CXX_COMPILER_LAUNCHER=ccache"]
    if not has_video():
        options.append("-DPS2X_ENABLE_FFMPEG=OFF")
    return options


def cmake_configure(job, source, build, options, fail):
    """Configures, starting over when the folder belongs to another place or generator."""
    cache = build / "CMakeCache.txt"
    if cache.is_file():
        text = cache.read_text(encoding="utf-8", errors="replace")
        home = re.search(r"^CMAKE_HOME_DIRECTORY:INTERNAL=(.*)$", text, re.M)
        ninja = "CMAKE_GENERATOR:INTERNAL=Ninja" in text
        if (home and Path(home[1]) != Path(source)) or ninja != ("Ninja" in options):
            shutil.rmtree(build)
    job.run(["cmake", "-S", source, "-B", build, *options], fail=fail)


def setup(job):
    job.say("Checking this computer")
    missing = [i for i in check() if i["required"] and not i["ok"]]
    if missing:
        for item in missing:
            job.log(f"Missing: {item['name']}. {item['hint']}")
        raise JobError("Install these first: " + ", ".join(i["name"] for i in missing) + ".")
    if not (ENGINE / "CMakeLists.txt").is_file():
        raise JobError(f"The engine folder is missing ({ENGINE}). Download EE2Native again.")
    HOME.mkdir(parents=True, exist_ok=True)

    job.say("Installing the disassembler")
    try:
        import rabbitizer  # noqa: F401
        job.log("The disassembler is already here.")
    except ImportError:
        job.run([sys.executable, "-m", "pip", "install", "--quiet", "--disable-pip-version-check", "--upgrade",
                 "--target", PYLIB, RABBITIZER], fail="Could not install the disassembler (rabbitizer) with pip.")
        if str(PYLIB) not in sys.path:
            sys.path.insert(0, str(PYLIB))
        import importlib
        importlib.invalidate_caches()
    from . import disasm
    import importlib
    if not disasm.available():
        importlib.reload(disasm)

    job.say("Downloading the decompiler (m2c)")
    _fetch(job, *M2C, M2C_DIR, "m2c")

    job.say("Building the recompiler (a few minutes the first time)")
    _build_tools(job)
    if not ready():
        raise JobError("Setup ended, but a part is still missing: " +
                       ", ".join(k for k, v in status().items() if v is False) + ".")
