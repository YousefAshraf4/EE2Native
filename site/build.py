#!/usr/bin/env python3
"""Makes the website version of EE2Native: a folder of plain files that any web server can offer.

    python site/build.py --out site-files           (needs Emscripten, CMake, Ninja, Git)
    python site/build.py --out site-files --serve   (and opens it on this computer)
"""
import argparse
import base64
import functools
import hashlib
import http.server
import io
import shutil
import subprocess
import sys
import tarfile
import urllib.request
import zipfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
sys.path.insert(0, str(ROOT))
from ee2native import engine  # noqa: E402

PYODIDE = ("https://registry.npmjs.org/pyodide/-/pyodide-314.0.8.tgz", "74Wq1kXOC+CCEzAfxuRAO701nAcCMLjf8NrwvWpu8S41dVMXwXmLQ05dYB+F4e46AdnGo0oq7YHSVUpHsoarLQ==")
PYODIDE_FILES = ("pyodide.mjs", "pyodide.asm.mjs", "pyodide.asm.wasm", "pyodide-lock.json", "python_stdlib.zip")
PAGES = ("index.html", "icon.svg", "page.js", "worker.js", "store.js")
FLAGS = "-fwasm-exceptions -msimd128 -msse4.1"                 # the sources use the SSE names of these instructions


def run(*command, **options):
    print("$", *command, flush=True)
    subprocess.run([str(c) for c in command], check=True, **options)


def tools(work):
    """The recompiler and the disassembler as WebAssembly."""
    build = work / "tools"
    run("emcmake", "cmake", "-S", ROOT / "engine", "-B", build, "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release",
        f"-DFETCHCONTENT_BASE_DIR={(work / 'deps').as_posix()}", "-DFETCHCONTENT_UPDATES_DISCONNECTED=ON",
        "-DPS2X_BUILD_RUNTIME=OFF", "-DPS2X_BUILD_TEST=OFF", "-DPS2X_BUILD_STUDIO=OFF",
        "-DCMAKE_C_FLAGS=-fwasm-exceptions", f"-DCMAKE_CXX_FLAGS={FLAGS}")
    run("cmake", "--build", build, "--parallel", "--target", "ps2_analyzer", "ps2_recomp", "disasm")
    return build / "out"


def pyodide(work):
    """Python for web pages."""
    url, wanted = PYODIDE
    file = work / url.rsplit("/", 1)[1]
    if not file.is_file():
        print("Downloading", url, flush=True)
        with urllib.request.urlopen(url, timeout=120) as answer:
            file.write_bytes(answer.read())
    data = file.read_bytes()
    if base64.b64encode(hashlib.sha512(data).digest()).decode() != wanted:
        file.unlink()
        sys.exit("The downloaded Pyodide is not the expected one.")
    with tarfile.open(fileobj=io.BytesIO(data)) as package:
        return {name: package.extractfile(f"package/{name}").read() for name in PYODIDE_FILES}


def m2c(work):
    """The decompiler's Python files, in the version that the desktop EE2Native installs."""
    url, commit = engine.M2C
    folder = work / "m2c"
    if not (folder / ".git").is_dir():
        run("git", "init", "--quiet", folder)
    run("git", "-C", folder, "fetch", "--quiet", "--depth", "1", url, commit)
    run("git", "-C", folder, "checkout", "--quiet", "FETCH_HEAD")
    return [*(folder / "m2c").rglob("*.py"), *(folder / "m2c_pycparser").rglob("*.py"), folder / "m2c_macros.h",
            folder / "LICENSE"], folder


def python_code(work):
    """Everything that Python needs, as one file."""
    made = io.BytesIO()
    with zipfile.ZipFile(made, "w", zipfile.ZIP_DEFLATED) as out:
        for path in sorted((ROOT / "ee2native").rglob("*")):
            if path.is_file() and path.suffix != ".pyc" and "web" not in path.relative_to(ROOT).parts:
                out.write(path, path.relative_to(ROOT).as_posix())
        for name in ("ee2n_web.py", "rabbitizer.py"):
            out.write(HERE / name, name)
        files, folder = m2c(work)
        for path in files:
            out.write(path, f"m2c/{path.relative_to(folder).as_posix()}")
    return made.getvalue()


def build(out, work):
    work.mkdir(parents=True, exist_ok=True)
    made = tools(work)
    shutil.rmtree(out / "tools", ignore_errors=True)
    (out / "tools").mkdir(parents=True)
    (out / "pyodide").mkdir(exist_ok=True)
    for name in ("ps2_analyzer", "ps2_recomp", "disasm"):
        for suffix in (".mjs", ".wasm"):
            shutil.copyfile(made / (name + suffix), out / "tools" / (name + suffix))
    for name, data in pyodide(work).items():
        (out / "pyodide" / name).write_bytes(data)
    (out / "ee2native.zip").write_bytes(python_code(work))
    for name in PAGES:
        shutil.copyfile(HERE / name, out / name)
    for name in ("app.js", "style.css"):
        shutil.copyfile(ROOT / "ee2native" / "web" / name, out / name)
    shutil.copyfile(ROOT / "demo" / "demo.elf", out / "demo.elf")
    shutil.copyfile(ROOT / "LICENSE", out / "LICENSE.txt")
    total = sum(p.stat().st_size for p in out.rglob("*") if p.is_file())
    print(f"Ready: {out} ({total / 1e6:.0f} MB)")


class Handler(http.server.SimpleHTTPRequestHandler):
    extensions_map = {**http.server.SimpleHTTPRequestHandler.extensions_map, ".mjs": "text/javascript",
                      ".js": "text/javascript", ".wasm": "application/wasm"}

    def log_message(self, *_):
        pass


def serve(out, port):
    server = http.server.ThreadingHTTPServer(("127.0.0.1", port), functools.partial(Handler, directory=str(out)))
    print(f"Open http://127.0.0.1:{server.server_address[1]}/ in your browser. Ctrl+C ends it.", flush=True)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--out", type=Path, default=engine.HOME / "site")
    parser.add_argument("--work", type=Path, default=engine.HOME / "build-site", help="folder for building")
    parser.add_argument("--serve", action="store_true", help="offer the finished site on this computer")
    parser.add_argument("--only-serve", action="store_true", help="the same, without building first")
    parser.add_argument("--port", type=int, default=8017)
    options = parser.parse_args()
    if not options.only_serve:
        build(options.out.resolve(), options.work.resolve())
    if options.serve or options.only_serve:
        serve(options.out.resolve(), options.port)
