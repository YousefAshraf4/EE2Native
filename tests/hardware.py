"""Compares EE2Native with a real PlayStation 2.

ps2autotests (https://github.com/unknownbrackets/ps2autotests) holds small PS2 programs and the text each one printed
on a real console. This makes a port of every program, runs it and compares the text line by line.

    python tests/hardware.py <ps2autotests folder> [part of a test name ...]

Everything is kept in workspace/hardware, so a second run only builds what changed.
`--built` uses the ports of the last run, `--interpret` runs them without their translated code.
"""
import concurrent.futures
import difflib
import json
import os
import re
import subprocess
import sys
import threading
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT))

from ee2native import engine  # noqa: E402
from ee2native.jobs import Job, JobError  # noqa: E402
from ee2native.project import TEMPLATES, Project  # noqa: E402

HOME = engine.HOME / "hardware"
engine.PROJECTS = HOME / "projects"

SECONDS = 40                           # long enough for the test that prints the most


def slug(name):
    return "hw-" + re.sub(r"[^a-z0-9]+", "-", name.lower())


def translate(name, program):
    """One process each: read the program and write its C++."""
    job = Job("translate")
    try:
        folder = engine.PROJECTS / slug(name)
        project = Project(slug(name)) if (folder / "project.json").is_file() else Project.create(job, program, slug(name))
        if not (project.cache / "analysis.json").is_file():
            project.analyze(job)
        project.recompile(job)
        project.write_port()
        project.sync_generated(job)
        return name, ""
    except (JobError, OSError) as error:
        return name, str(error)


def build(names):
    host = HOME / "host"
    host.mkdir(parents=True, exist_ok=True)
    text = (TEMPLATES / "HostCMakeLists.txt").read_text(encoding="utf-8")
    text += "".join(f'include("{(engine.PROJECTS / slug(n) / "port" / "port.cmake").as_posix()}")\n' for n in names)
    (host / "CMakeLists.txt").write_text(text, encoding="utf-8")
    options = [*engine.cmake_options(), f"-DEE2N_ENGINE_DIR={engine.ENGINE.as_posix()}",
               "-DPS2X_ENABLE_AGRESSIVE_LOGS=OFF", "-DPS2X_ENABLE_LTO=OFF", "-DPS2X_ENABLE_DEBUG_UI=OFF"]
    if os.name != "nt":                                       # quicker to build, and the results are the same
        options.append("-DCMAKE_CXX_FLAGS_RELEASE=-O1")
    log = HOME / "build.log"
    with open(log, "w", encoding="utf-8") as out:
        for command in (["cmake", "-S", host, "-B", HOME / "build", *options],
                        ["cmake", "--build", HOME / "build", "--config", "Release", "--parallel", "--",
                         "-k", "0"] if "Ninja" in options else
                        ["cmake", "--build", HOME / "build", "--config", "Release", "--parallel"]):
            subprocess.run([str(c) for c in command], stdout=out, stderr=subprocess.STDOUT)
    return log


def execute(name, program):
    project = Project(slug(name))
    if not project.exe.is_file():
        return name, None
    process = subprocess.Popen([str(project.exe), str(program)], stdout=subprocess.PIPE, stderr=subprocess.DEVNULL,
                               cwd=project.exe.parent)
    lines = []
    timer = threading.Timer(SECONDS, process.kill)
    timer.start()
    try:
        for raw in process.stdout:
            line = raw.decode("utf-8", "replace").rstrip()
            lines.append(line)
            if "-- TEST END" in line:
                break
    finally:
        timer.cancel()
        process.kill()
        process.wait()
    text = "\n".join(lines)
    at = text.find("-- TEST BEGIN")
    return name, text[at:].splitlines() if at >= 0 else []


def expected(program):
    text = program.with_suffix(".expected").read_text(encoding="utf-8", errors="replace")
    return [line.rstrip() for line in text.splitlines()]


def compare(wanted, got):
    """How many of the console's lines came out right, and the first differences."""
    ours = re.compile(r"INFO:|WARNING: (?!DMA )")            # the window library's own messages
    wanted, got = [w for w in wanted if w], [g for g in got if g and not ours.match(g)]
    same = sum(block.size for block in difflib.SequenceMatcher(None, wanted, got, autojunk=False).get_matching_blocks())
    changes = [d for d in difflib.unified_diff(wanted, got, "console", "port", lineterm="", n=0)][2:]
    return same, len(wanted), changes


def prepare(programs, workers):
    engine.refresh(Job("tests"))                              # once, before several programs need it at the same time
    start = time.time()
    with concurrent.futures.ProcessPoolExecutor(workers) as pool:
        broken = {n: e for n, e in pool.map(translate, programs, programs.values()) if e}
    for name, error in broken.items():
        print(f"{name}: {error.splitlines()[0]}")
    print(f"translated {len(programs) - len(broken)} programs in {time.time() - start:.0f} s", flush=True)
    start = time.time()
    log = build([n for n in programs if n not in broken])
    print(f"built in {time.time() - start:.0f} s, log in {log}", flush=True)


def main():
    flags, arguments = [a for a in sys.argv[1:] if a.startswith("--")], [a for a in sys.argv[1:] if not a.startswith("--")]
    if not arguments or set(flags) - {"--interpret", "--built"}:
        sys.exit(__doc__)
    if "--interpret" in flags:
        os.environ["EE2N_INTERPRET_ALL"] = "1"
    tests = Path(arguments[0]).resolve() / "tests"
    picks = arguments[1:]
    programs = {p.relative_to(tests).with_suffix("").as_posix(): p for p in sorted(tests.rglob("*.elf"))
                if p.with_suffix(".expected").is_file()}
    if picks:
        programs = {n: p for n, p in programs.items() if any(pick in n for pick in picks)}
    if not programs:
        sys.exit("No test programs found there.")
    workers = os.cpu_count() or 2
    if "--built" not in flags:
        prepare(programs, workers)
    results, details = {}, []
    with concurrent.futures.ThreadPoolExecutor(workers) as pool:
        for name, got in pool.map(execute, programs, programs.values()):
            if got is None:
                results[name] = (0, len(expected(programs[name])), "did not build")
                continue
            same, total, changes = compare(expected(programs[name]), got)
            results[name] = (same, total, "")
            details += [f"== {name}: {same} of {total}", *changes, ""]
    for name, (same, total, note) in results.items():
        print(f"{'ok  ' if same == total else 'DIFF'} {name:32} {same:4} of {total:4} {note}")
    good = sum(1 for same, total, _ in results.values() if same == total)
    lines = sum(same for same, _, _ in results.values()), sum(total for _, total, _ in results.values())
    print(f"{good} of {len(results)} programs match a real PS2 exactly; {lines[0]} of {lines[1]} lines "
          f"({100 * lines[0] / max(1, lines[1]):.1f}%)")
    (HOME / "differences.txt").write_text("\n".join(details), encoding="utf-8")
    (HOME / "results.json").write_text(json.dumps(results, indent=1), encoding="utf-8")
    print(f"Differences: {HOME / 'differences.txt'}")
    return 0 if good == len(results) else 1


if __name__ == "__main__":
    sys.exit(main())
