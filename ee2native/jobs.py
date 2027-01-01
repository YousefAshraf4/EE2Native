"""Runs long work in the background and keeps its log."""
import inspect
import os
import re
import signal
import subprocess
import sys
import threading
import time


_PROGRESS = re.compile(r"^(?:remote: )?(?:Resolving deltas|Receiving objects|Counting objects|Compressing objects|"
                       r"Updating files): +\d+%")


class JobError(Exception):
    """A failure with a message meant for the user."""


class Cancelled(JobError):
    pass


class Job:
    def __init__(self, title, project=None):
        self.title, self.project = title, project
        self.lines, self.dropped = [], 0
        self.step, self.state, self.error = "", "running", ""
        self.started, self.ended = time.time(), None
        self.process = None
        self.stop = threading.Event()
        self.lock = threading.Lock()
        self.echo = False

    def log(self, text):
        with self.lock:
            for line in str(text).splitlines() or [""]:
                self.lines.append(line)
            if len(self.lines) > 20000:
                cut = len(self.lines) - 15000
                del self.lines[:cut]
                self.dropped += cut
        if self.echo:
            print(text, flush=True)

    def say(self, step):
        self.check()
        self.step = step
        self.log(f"== {step}")

    def check(self):
        if self.stop.is_set():
            raise Cancelled("Stopped.")

    def run(self, command, cwd=None, env=None, fail="The command failed.", on_line=None, quiet=False, timeout=None):
        """Runs a program, copying its output to the log. Returns the exit code when fail is None."""
        self.check()
        if not quiet:
            self.log("$ " + " ".join(str(c) for c in command))
        options = {}
        if os.name == "nt":
            options["creationflags"] = subprocess.CREATE_NEW_PROCESS_GROUP | subprocess.CREATE_NO_WINDOW
        else:
            options["start_new_session"] = True
        try:
            process = subprocess.Popen([str(c) for c in command], cwd=cwd, env={**os.environ, **(env or {})},
                                       stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                       text=True, encoding="utf-8", errors="replace", **options)
        except OSError as error:
            raise JobError(f"Could not start {command[0]}: {error.strerror or error}") from error
        self.process = process
        timer = None
        self.timed_out = False
        if timeout:
            def expire():
                self.timed_out = True
                kill_tree(process)
            timer = threading.Timer(timeout, expire)
            timer.daemon = True
            timer.start()
        if self.stop.is_set():
            kill_tree(process)
        try:
            for line in process.stdout:
                line = line.rstrip("\r\n")
                if _PROGRESS.search(line):                    # Git repeats these hundreds of times
                    continue
                if not on_line or on_line(line) is not False:
                    self.log(line)
            code = process.wait()
        finally:
            if timer:
                timer.cancel()
            self.process = None
        self.check()
        if code and fail and not self.timed_out:
            raise JobError(fail)
        return code

    def cancel(self):
        self.stop.set()
        process = self.process
        if process:
            kill_tree(process)


def kill_tree(process):
    if process.poll() is not None:
        return
    try:
        if os.name == "nt":
            subprocess.run(["taskkill", "/F", "/T", "/PID", str(process.pid)], capture_output=True, check=False)
        else:
            os.killpg(process.pid, signal.SIGKILL)
    except (OSError, ProcessLookupError):
        process.kill()


class Runner:
    """One job at a time: builds share a folder, and two games at once help nobody."""

    def __init__(self):
        self.current = None
        self.lock = threading.Lock()

    def start(self, title, work, project=None):
        with self.lock:
            if self.current and self.current.state == "running":
                raise JobError(f"“{self.current.title}” is still running. Stop it or wait for it to finish.")
            job = self.current = Job(title, project)

        self.launch(self.steps(job, work))
        return job

    def launch(self, steps):
        threading.Thread(target=lambda: [None for _ in steps], daemon=True).start()

    @staticmethod
    def steps(job, work):
        """Does the work. Where it is a generator, this is one too, so that a web page can go on between its steps."""
        try:
            result = work(job)
            if inspect.isgenerator(result):
                for _ in result:
                    job.check()
                    yield
            job.state = "done"
            job.log("Finished.")
        except Cancelled:
            job.state = "stopped"
            job.log("Stopped.")
        except JobError as error:
            job.state, job.error = "failed", str(error)
            job.log(f"ERROR: {error}")
        except Exception as error:                            # a bug: keep the details in the log
            import traceback
            job.state, job.error = "failed", f"{type(error).__name__}: {error}"
            job.log(traceback.format_exc())
        finally:
            job.ended = time.time()


def run_here(title, work):
    """The command-line version: same work, log on the terminal."""
    job = Job(title)
    job.echo = True
    try:
        work(job)
    except KeyboardInterrupt:
        job.cancel()
        sys.exit("Stopped.")
    except JobError as error:
        sys.exit(f"ERROR: {error}")
    return job
