"""EE2Native inside a web page: the same code as on a computer, with the parts that a page cannot have replaced.

`worker.js` loads this, offers it its functions as the module `ee2n_page`, and calls `request` and `step`.
"""
import json
import os
import shutil
import sys
import tempfile
import time
import traceback
from pathlib import Path

import ee2n_page

os.environ["EE2N_HOME"] = "/ee2n"                              # kept in the browser's storage
APP = Path(__file__).resolve().parent
sys.path.insert(0, str(APP / "m2c"))

from ee2native import bundle, engine, jobs, m2c_worker, project, server  # noqa: E402
from ee2native.jobs import JobError  # noqa: E402
from ee2native.project import Project  # noqa: E402

TOOLS = APP / "tools"
SLOW = 60                              # seconds for the decompiler with one function
sys.setrecursionlimit(6000)


# ---- programs of the engine: WebAssembly instead of processes

engine.M2C_DIR = APP / "m2c"
engine.PROJECTS.mkdir(parents=True, exist_ok=True)
engine.find_tool = lambda name: TOOLS / name
engine.refresh = lambda job: None
engine.ready = lambda: True
engine.status = lambda: {"home": "", "disassembler": True, "decompiler": True, "engine": True, "tools": True}
engine.check = lambda: []


class PageJob(jobs.Job):
    def log(self, text):
        if text.startswith("Files are in "):                  # a folder that only Python sees
            text = "The files are in the project that you download."
        super().log(text)
        ee2n_page.log(text)

    def say(self, step):
        super().say(step)
        ee2n_page.job(json.dumps(facts(self)))

    def run(self, command, cwd=None, env=None, fail="The command failed.", on_line=None, quiet=False, timeout=None):
        self.check()
        self.timed_out = False
        code, text = json.loads(ee2n_page.run_tool(Path(command[0]).name, json.dumps([str(c) for c in command[1:]]),
                                                   str(cwd)))
        for line in text.splitlines():
            if not on_line or on_line(line) is not False:
                self.log(line)
        if code and fail:
            raise JobError(fail)
        return code


def facts(job):
    return {"id": int(job.started * 1000), "title": job.title, "project": job.project, "step": job.step,
            "state": job.state, "error": job.error}


class PageRunner(jobs.Runner):
    """Jobs without threads: the page asks for the next step, and can do something else between two steps."""
    steps_left = None

    def launch(self, steps):
        ee2n_page.job(json.dumps(facts(self.current)))
        self.steps_left = steps


def step():
    """Goes on with the job. False when there is nothing more to do."""
    runner = server.runner
    if runner.steps_left is None:
        return False
    try:
        next(runner.steps_left)
        return True
    except StopIteration:
        runner.steps_left = None
        ee2n_page.job(json.dumps(facts(runner.current)))
        return False


jobs.Job = PageJob
server.runner = PageRunner()


# ---- the decompiler: in this process, with a limit on its time

class TooSlow(Exception):
    pass


class Limit:
    """Ends Python code that runs for too long. Every call of a function looks at the clock now and then."""

    def __init__(self, seconds):
        self.end, self.calls = time.monotonic() + seconds, 0

    def __enter__(self):
        monitor = sys.monitoring
        monitor.use_tool_id(monitor.PROFILER_ID, "ee2native")
        monitor.register_callback(monitor.PROFILER_ID, monitor.events.PY_START, self.look)
        monitor.set_events(monitor.PROFILER_ID, monitor.events.PY_START)

    def look(self, *_):
        self.calls += 1
        if self.calls & 1023 == 0 and time.monotonic() > self.end:
            sys.monitoring.set_events(sys.monitoring.PROFILER_ID, 0)
            raise TooSlow("it takes too long")

    def __exit__(self, *_):
        sys.monitoring.set_events(sys.monitoring.PROFILER_ID, 0)
        sys.monitoring.free_tool_id(sys.monitoring.PROFILER_ID)


def _decompile_many(self, functions, timeout=None):
    program = self.program()
    with tempfile.TemporaryDirectory() as folder:
        for start, end in functions:
            source = project.disasm.assembly(program, start, end, for_decompiler=True)
            with Limit(timeout or SLOW):
                text = m2c_worker.decompile(source, folder)
            yield start, text


Project._decompile_many = _decompile_many
Project.whole_disc = False


# ---- what the page can ask for

class PageApi(server.Api):
    def start(self, what, slug=None, **options):
        def translate(job, one):
            one.analyze(job)
            yield
            one.recompile(job)
            yield

        def create(job):
            one = Project.create(job, options["source"], options.get("name", ""))
            one.data["source"] = os.path.basename(str(options["source"]))
            one.save()
            yield
            yield from translate(job, one)

        def again(job):
            yield from translate(job, Project(slug))
        if what == "new":
            server.runner.start("New project", create)
        elif what == "make":
            server.runner.start("Translate to C++", again, slug)
        else:
            super().start(what, slug, **options)

    def pack(self, slug):
        """The project as one file for the page to save."""
        target = Path(tempfile.gettempdir()) / f"{slug}.zip"
        bundle.save(self._changing(slug), target)
        return {"path": str(target), "name": f"{slug}-ee2native.zip"}


api = PageApi()


def request(name, options):
    """Does what the page asks. The answer is JSON, like that of the window's own server."""
    method = None if name.startswith("_") else getattr(api, name, None)
    try:
        if not method:
            raise JobError("That needs EE2Native on a computer.")
        return json.dumps({"result": method(**json.loads(options))}, ensure_ascii=False)
    except (JobError, OSError) as error:
        return json.dumps({"error": str(error)})
    except Exception as error:                                # a bug: say so instead of leaving the page waiting
        traceback.print_exc()
        return json.dumps({"error": f"{type(error).__name__}: {error}"})


def cancel():
    if server.runner.current:
        server.runner.current.stop.set()


def current():
    """The project of the job."""
    return server.runner.current.project if server.runner.current else None


def forget(path):
    """Removes a file that the page has dealt with."""
    path = Path(path)
    shutil.rmtree(path, ignore_errors=True) if path.is_dir() else path.unlink(missing_ok=True)
