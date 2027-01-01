"""The app window: a page in the browser, served to this computer only."""
import hmac
import json
import mimetypes
import os
import secrets
import subprocess
import sys
import threading
import time
import webbrowser
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import parse_qs, urlsplit

from . import __version__, bundle, disasm, engine
from .jobs import JobError, Runner
from .project import Project, list_projects

WEB = Path(__file__).resolve().parent / "web"
FILES = {"/": "index.html", "/app.js": "app.js", "/style.css": "style.css"}
PAGE = 200                             # rows of a list in one answer
runner = Runner()


def _address(value):
    try:
        return value if isinstance(value, int) else int(str(value).strip(), 16)
    except ValueError:
        raise JobError(f"“{value}” is not a hexadecimal number.") from None


def _job(after=None):
    job = runner.current
    if not job:
        return None
    lines, position = [], 0
    with job.lock:
        position = job.dropped + len(job.lines)
        if after is not None:
            lines = job.lines[max(0, after - job.dropped):][-4000:]
    return {"id": int(job.started * 1000), "title": job.title, "project": job.project, "step": job.step,
            "state": job.state, "error": job.error, "seconds": round((job.ended or time.time()) - job.started),
            "lines": lines, "position": position}


def _open_folder(path):
    path = Path(path)
    while not path.exists():
        path = path.parent
    if os.name == "nt":
        subprocess.Popen(["explorer", str(path)] if path.is_dir() else ["explorer", f"/select,{path}"])
    else:
        folder = path if path.is_dir() else path.parent
        try:
            subprocess.Popen(["open" if sys.platform == "darwin" else "xdg-open", str(folder)],
                             stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        except OSError as error:
            raise JobError(f"The folder is {folder}.") from error


class Api:
    """One method for each request. The arguments are the fields of the JSON that the page sends."""

    # ---- the computer, projects, jobs

    def state(self):
        return {"version": __version__, "ready": engine.ready(), "status": engine.status(), "job": _job(),
                "projects": [p.summary() for p in list_projects()]}

    def check(self):
        return engine.check()

    def job(self, after=0):
        return _job(after)

    def stop(self):
        if runner.current and runner.current.state == "running":
            runner.current.cancel()

    def browse(self, path=""):
        """The page cannot read this computer's folders itself, so the choice of a file goes through here."""
        if path == "" and os.name == "nt":
            drives = [f"{letter}:\\" for letter in "ABCDEFGHIJKLMNOPQRSTUVWXYZ" if os.path.exists(f"{letter}:\\")]
            return {"path": "", "parent": None, "folders": [{"name": d, "path": d} for d in drives], "files": []}
        folder = Path(os.path.expanduser(path or "~"))
        if not folder.is_dir():
            raise JobError(f"There is no folder at {folder}.")
        folders, files = [], []
        try:
            entries = sorted(folder.iterdir(), key=lambda e: e.name.lower())
        except OSError as error:
            raise JobError(f"This folder cannot be read: {error.strerror}.") from error
        for entry in entries:
            if entry.name.startswith("."):
                continue
            try:
                if entry.is_dir():
                    folders.append({"name": entry.name, "path": str(entry)})
                else:
                    files.append({"name": entry.name, "path": str(entry), "size": entry.stat().st_size})
            except OSError:
                continue
        top = folder.resolve().parent == folder.resolve()
        return {"path": str(folder), "parent": ("" if os.name == "nt" else None) if top else str(folder.resolve().parent),
                "folders": folders, "files": files}

    def start(self, what, slug=None, **options):
        if what == "setup":
            runner.start("Setup", engine.setup)
            return
        if what == "new":
            source = options.get("source", "")

            def create(job):
                project = Project.create(job, source, options.get("name", ""))
                if options.get("make", True):
                    project.make(job)
            if not str(source).strip():
                raise JobError("Choose a disc image, a folder or a program file first.")
            runner.start("New project", create)
            return
        project = Project(slug)
        work = {"make": ("Make the port", project.make),
                "run": ("Run the port", project.run),
                "autofix": ("Test and fix", project.autofix),
                "decompile": ("Decompile everything", project.decompile_steps),
                "disc": ("Add the disc", lambda job: bundle.add_disc(project, job, options.get("source", ""))),
                "export": ("Pack the port", lambda job: project.export(job, bool(options.get("disc"))))}
        if what not in work:
            raise JobError("Unknown job.")
        title, function = work[what]
        runner.start(title, function, slug)

    def _changing(self, slug):
        """A project that may be changed now: long jobs write the project's file at their end."""
        job = runner.current
        if job and job.state == "running" and job.project == slug and job.title != "Run the port":
            raise JobError(f"Wait until “{job.title}” has finished, or stop it.")
        return Project(slug)

    # ---- one project

    def project(self, slug):
        project = Project(slug)
        project.data["opened"] = time.time()
        if not (runner.current and runner.current.state == "running" and runner.current.project == slug):
            project.save()
        result = project.summary()
        result["modules"] = [{"program": os.path.basename(m["program"]), "functions": len(m["functions"]),
                              "addr": min(f[0] for f in m["functions"])} for m in project.modules().modules if m["functions"]]
        result.update(sources=project.sources(), notes=project.data.get("notes", {}), folder=str(project.dir),
                      screen=(project.cache / "screen.png").is_file(), names={})
        if result["steps"]["analyzed"]:
            program = project.program()
            addresses = [f["addr"] for f in result["fixes"]] + [p["addr"] for p in result["patches"]]
            addresses += [a for s in result["sources"] for a in s["replaces"] + s["hooks"]]
            result["names"] = {f"{a:08X}": program.describe(a) for a in addresses}
            result["symbols"] = program.has_symbols
        return result

    def delete(self, slug):
        self._changing(slug).delete()

    def use_program(self, slug, program):
        self._changing(slug).use_program(program)

    def open(self, slug, what="project", path=""):
        project = Project(slug)
        _open_folder({"project": project.dir, "export": project.dir / "export", "decompiled": project.dir / "decompiled",
                      "port": project.port / "bin"}.get(what) or project.source_path(path))

    # ---- functions and text

    def functions(self, slug, search="", skip=0):
        project = Project(slug)
        program = project.program()
        search = search.lower().strip()
        rows = []
        for start, end, _ in program.functions:
            name = program.name(start)
            if not search or search in name.lower() or search in f"{start:08x}":
                rows.append((start, end, name))
        notes = project.data.get("notes", {})
        return {"total": len(rows), "rows": [
            {"addr": s, "size": e - s, "name": n, "own": s in program.renames, "note": f"{s:08X}" in notes}
            for s, e, n in rows[skip:skip + PAGE]]}

    def function(self, slug, addr):
        project = Project(slug)
        program = project.program()
        found = program.function_at(_address(addr))
        if not found:
            raise JobError(f"There is no function at 0x{_address(addr):08X}.")
        start, end = found
        inside = lambda site: start <= site < end                                             # noqa: E731
        calls = sorted(target for target, sites in program.calls.items() if any(map(inside, sites)))
        texts = [text for address, text in program.strings if any(map(inside, program.refs.get(address, [])))]
        return {"addr": start, "end": end, "name": program.name(start), "original": program.base_names.get(start, ""),
                "note": project.data.get("notes", {}).get(f"{start:08X}", ""),
                "callers": [{"addr": a, "name": program.name(a)} for a in sorted(program.callers(start))],
                "calls": [{"addr": a, "name": program.name(a)} for a in calls],
                "pointers": len(program.pointers.get(start, [])), "texts": texts[:40],
                "fixes": [f for f in project.data["fixes"] if start <= f["addr"] < end],
                "sources": [s for s in project.sources() if any(start <= a < end for a in s["replaces"] + s["hooks"])]}

    def code(self, slug, addr, view="c"):
        project = Project(slug)
        if view == "c":
            return project.decompile(_address(addr))
        if view == "cpp":
            return project.generated_code(_address(addr))
        program = project.program()
        found = program.function_at(_address(addr))
        if not found:
            raise JobError("There is no function at that address.")
        return disasm.assembly(program, *found)

    def strings(self, slug, search="", skip=0):
        program = Project(slug).program()
        search = search.lower()
        rows = [(a, t) for a, t in program.strings if search in t.lower()]
        result = []
        for address, text in rows[skip:skip + PAGE]:
            users = {}
            for site in program.refs.get(address, []):
                found = program.function_at(site)
                if found:
                    users[found[0]] = program.name(found[0])
            result.append({"addr": address, "text": text, "users": [{"addr": a, "name": n} for a, n in users.items()][:6]})
        return {"total": len(rows), "rows": result}

    def rename(self, slug, addr, name):
        self._changing(slug).rename(_address(addr), name)

    def note(self, slug, addr, text):
        self._changing(slug).note(_address(addr), text)

    def import_map(self, slug, path):
        return self._changing(slug).import_map(path)

    # ---- fixes, patches, own code

    def add_fix(self, slug, kind, addr, handler="", note=""):
        self._changing(slug).add_fix(kind, _address(addr), handler.strip(), note)

    def remove_fix(self, slug, kind, addr):
        self._changing(slug).remove_fix(kind, _address(addr))

    def add_patch(self, slug, addr, value, size=4, when="boot", note=""):
        return self._changing(slug).add_patch(_address(addr), _address(value), int(size), when, note)

    def remove_patch(self, slug, addr):
        self._changing(slug).remove_patch(_address(addr))

    def import_pnach(self, slug, path):
        return self._changing(slug).import_pnach(path)

    def own_code(self, slug, addr, hook=False):
        return self._changing(slug).replace_function(_address(addr), bool(hook))

    def read_source(self, slug, path):
        return Project(slug).source_path(path).read_text(encoding="utf-8", errors="replace")

    def write_source(self, slug, path, text):
        target = Project(slug).source_path(path)
        if not target.is_file():
            raise JobError("That file does not exist any more.")
        target.write_text(text, encoding="utf-8", newline="\n")

    def delete_source(self, slug, path):
        self._changing(slug).source_path(path).unlink(missing_ok=True)


class Handler(BaseHTTPRequestHandler):
    server_version = "EE2Native"
    protocol_version = "HTTP/1.1"

    def log_message(self, *_):
        pass

    def _answer(self, code, data, kind="application/json"):
        body = data if isinstance(data, bytes) else json.dumps(data, ensure_ascii=False).encode("utf-8")
        self.send_response(code)
        self.send_header("Content-Type", kind + ("; charset=utf-8" if kind.startswith(("text", "application/j")) else ""))
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.send_header("X-Content-Type-Options", "nosniff")
        self.send_header("Referrer-Policy", "no-referrer")
        self.send_header("Content-Security-Policy", "default-src 'none'; script-src 'self'; style-src 'self'; "
                         "img-src 'self' blob: data:; connect-src 'self'; base-uri 'none'; form-action 'none'; "
                         "frame-ancestors 'none'")
        self.end_headers()
        self.wfile.write(body)

    def _allowed(self, key):
        """Other web pages must not reach this server: not by a name that points here, and not without the key."""
        port = self.server.server_address[1]
        if self.headers.get("Host") not in (f"127.0.0.1:{port}", f"localhost:{port}"):
            return False
        return hmac.compare_digest((key or "").encode(), self.server.key.encode())

    def do_GET(self):
        url = urlsplit(self.path)
        query = parse_qs(url.query)
        if url.path in ("/app.js", "/style.css"):            # nothing in them is private
            allowed = self._allowed(self.server.key)
        else:
            allowed = self._allowed((query.get("key") or [""])[0])
        if not allowed:
            self._answer(403, b"Start EE2Native again and use the address that it shows.", "text/plain")
            return
        if url.path == "/screen":
            try:
                self._answer(200, (Project((query.get("slug") or [""])[0]).cache / "screen.png").read_bytes(), "image/png")
            except (JobError, OSError):
                self._answer(404, b"No picture yet.", "text/plain")
            return
        name = FILES.get(url.path)
        if not name:
            self._answer(404, b"Not found.", "text/plain")
            return
        self._answer(200, (WEB / name).read_bytes(), mimetypes.guess_type(name)[0] if name != "app.js" else "text/javascript")

    def do_POST(self):
        size = int(self.headers.get("Content-Length") or 0)
        body = self.rfile.read(min(size, 16_000_000))
        if not self._allowed(self.headers.get("X-EE2Native-Key")):
            self._answer(403, {"error": "Start EE2Native again and use the address that it shows."})
            return
        name = self.path.removeprefix("/api/")
        method = None if name.startswith("_") else getattr(self.server.api, name, None)
        if not method:
            self._answer(404, {"error": "Unknown request."})
            return
        try:
            self._answer(200, {"result": method(**json.loads(body or b"{}"))})
        except JobError as error:
            self._answer(400, {"error": str(error)})
        except (BrokenPipeError, ConnectionError):
            pass
        except Exception as error:                            # a bug: say so instead of leaving the page waiting
            import traceback
            traceback.print_exc()
            self._answer(500, {"error": f"{type(error).__name__}: {error}"})


class Server(ThreadingHTTPServer):
    daemon_threads = True

    def __init__(self, port):
        super().__init__(("127.0.0.1", port), Handler)
        self.key = secrets.token_urlsafe(24)
        self.api = Api()

    @property
    def address(self):
        return f"http://127.0.0.1:{self.server_address[1]}/?key={self.key}"

    def handle_error(self, request, client_address):          # a closed browser tab is not worth a message
        if not isinstance(sys.exc_info()[1], ConnectionError):
            super().handle_error(request, client_address)


def serve(port=0, browser=True):
    server = Server(port)
    print(f"EE2Native is open in your browser: {server.address}\nKeep this window open. Ctrl+C ends it.", flush=True)
    if browser:
        threading.Timer(0.3, webbrowser.open, [server.address]).start()
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        server.api.stop()
        server.server_close()
    return 0
