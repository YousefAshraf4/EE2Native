"""Command line: every step of a port is one command."""
import argparse
import errno
import os
import sys

from . import __version__, bundle, engine
from .jobs import JobError, run_here


def main(argv=None):
    for stream in (sys.stdout, sys.stderr):                   # Windows consoles lack some characters
        if hasattr(stream, "reconfigure"):
            stream.reconfigure(errors="replace", line_buffering=True)
    parser = argparse.ArgumentParser(prog="ee2native", description="Reverse engineer, decompile and recompile PS2 "
                                     "programs into native PC ports. Without a command, its window opens in your browser.")
    parser.add_argument("--version", action="version", version=f"EE2Native {__version__}")
    commands = parser.add_subparsers(dest="command", metavar="command")

    def command(name, text, *arguments):
        sub = commands.add_parser(name, help=text, description=text)
        for names, options in arguments:
            sub.add_argument(*names, **options)
        return sub
    project = (("project",), {"help": "project name, as `list` shows it"})
    address = (("address",), {"help": "function name or hexadecimal address"})

    command("app", "open the window of EE2Native in your browser",
            (("--port",), {"type": int, "default": 0, "help": "port on this computer; a free one by default"}),
            (("--no-browser",), {"action": "store_true", "help": "only show the address"}))
    command("setup", "build the engine and install the decompiler")
    command("doctor", "show what this computer has and what is missing")
    command("list", "list projects")
    command("new", "create a project from a disc image, a folder or a program file",
            (("source",), {}), (("--name",), {"default": ""}),
            (("--make",), {"action": "store_true", "help": "also analyse, recompile and build it"}))
    command("make", "analyse, recompile and build", project)
    command("disc", "add the disc to a project that was started on the website", project,
            (("source",), {"help": "disc image, or folder with its files"}))
    command("run", "run the port", project, (("--seconds",), {"type": int, "help": "stop after this long"}),
            (("--autoplay",), {"action": "store_true", "help": "press Start and Cross in turn"}))
    command("autofix", "run, apply fixes and repeat", project, (("--rounds",), {"type": int, "default": 12}),
            (("--seconds",), {"type": int, "default": 20}))
    command("functions", "list functions", project, (("search",), {"nargs": "?", "default": ""}))
    command("asm", "show the assembly of a function", project, address)
    command("c", "show the decompiled C of a function", project, address)
    command("callers", "show what calls a function or uses an address", project, address)
    command("strings", "list the text in the program and where it is used", project,
            (("search",), {"nargs": "?", "default": ""}))
    command("rename", "give a function a name of your own", project, address,
            (("name",), {"help": "new name; an empty one (\"\") brings the old name back"}))
    command("decompile", "write C and assembly for every function to files", project)
    command("replace", "create a C++ file that takes over a function", project, address)
    command("hook", "create a C++ file that runs before an instruction", project, address)
    command("fix", "skip or bind a function, or add an entry point", project,
            (("kind",), {"choices": ["ret0", "ret1", "reta0", "bind", "entry"]}), address,
            (("handler",), {"nargs": "?", "default": "", "help": "for bind: PS2 library function name"}))
    command("pnach", "import a PCSX2 patch file", project, (("file",), {}))
    command("map", "import a Ghidra function list", project, (("file",), {}))
    command("export", "pack the port", project,
            (("--with-disc",), {"action": "store_true", "help": "include your disc files, for your own use"}))
    options = parser.parse_args(argv)

    try:
        if options.command in (None, "app"):
            from .server import serve
            return serve(getattr(options, "port", 0), not getattr(options, "no_browser", False))
        return _run(options)
    except JobError as error:
        sys.exit(f"ERROR: {error}")
    except OSError as error:
        if not isinstance(error, BrokenPipeError) and (os.name != "nt" or error.errno != errno.EINVAL):
            raise
        # The reader, such as `head`, has seen enough. Windows calls that an invalid argument.
        os.dup2(os.open(os.devnull, os.O_WRONLY), sys.stdout.fileno())
        return 0


def _run(o):
    from .project import Project, list_projects
    if o.command == "doctor":
        for item in engine.check():
            mark = "ok     " if item["ok"] else "MISSING" if item["required"] else "missing"
            print(f"{mark}  {item['name']}. {item['why']}" + (f"  Install: {item['hint']}"
                                                             if not item["ok"] and item["hint"] else ""))
        for key, value in engine.status().items():
            print(f"{key}: {value if isinstance(value, str) else 'ready' if value else 'not set up'}")
        return 0
    if o.command == "setup":
        run_here("Setup", engine.setup)
        return 0
    if o.command == "list":
        for p in list_projects():
            steps = p.summary()["steps"]
            print(f"{p.slug:30} {p.data['name']:30} {'built' if steps['built'] else 'recompiled' if steps['recompiled'] else 'analysed' if steps['analyzed'] else 'new'}")
        return 0
    if o.command == "new":
        def work(job):
            created = Project.create(job, o.source, o.name)
            if o.make:
                created.make(job)
            job.log(f"Project: {created.slug}")
        run_here("New project", work)
        return 0

    p = Project(o.project)
    if "address" in o:
        text, o.address = o.address, p.program().address(o.address)
        if o.address is None:
            raise JobError(f"There is no function called {text}. `functions {o.project}` lists them.")
    jobs = {"make": p.make, "decompile": p.decompile_all,
            "disc": lambda job: bundle.add_disc(p, job, o.source),
            "run": lambda job: p.run(job, o.seconds, o.autoplay),
            "autofix": lambda job: p.autofix(job, o.rounds, o.seconds),
            "export": lambda job: p.export(job, o.with_disc)}
    if o.command in jobs:
        run_here(o.command, jobs[o.command])
    elif o.command == "functions":
        program = p.program()
        for start, end, _ in program.functions:
            if o.search.lower() in program.name(start).lower() or o.search.lower() in f"{start:08x}":
                print(f"{start:08X} {end - start:7} {program.name(start)}")
    elif o.command == "asm":
        from . import disasm
        program = p.program()
        function = program.function_at(o.address)
        if not function:
            raise JobError("There is no function at that address.")
        print(disasm.assembly(program, *function))
    elif o.command == "c":
        print(p.decompile(o.address))
    elif o.command == "callers":
        program = p.program()
        for start, sites in sorted(program.callers(o.address).items()):
            print(f"called by   {program.name(start)} at " + ", ".join(f"0x{site:08X}" for site in sites))
        for site in program.refs.get(o.address, []):
            print(f"used by     {program.describe(site)} at 0x{site:08X}")
        for site in program.pointers.get(o.address, []):
            print(f"pointer in  data at 0x{site:08X}")
    elif o.command == "strings":
        program = p.program()
        for addr, text in program.strings:
            if o.search.lower() in text.lower():
                users = sorted({program.describe(site).split("+")[0] for site in program.refs.get(addr, [])})
                print(f"{addr:08X} {text!r}" + (f"  used by {', '.join(users[:4])}" if users else ""))
    elif o.command == "rename":
        function = p.program().function_at(o.address)
        if not function:
            raise JobError("There is no function at that address.")
        p.rename(function[0], o.name)
        print("Saved. Run `make` to use the name in the C++ code too.")
    elif o.command in ("replace", "hook"):
        print(p.source_path(p.replace_function(o.address, o.command == "hook")))
    elif o.command == "fix":
        p.add_fix(o.kind, o.address, o.handler)
        print("Saved. Run `make` to recompile." if o.kind == "entry" else "Saved. It applies the next time the port runs.")
    elif o.command == "pnach":
        added, skipped = p.import_pnach(o.file)
        print(f"{added} patches added" + (f", {skipped} not supported" if skipped else "") +
              (". Run `make`: some change code." if any(x.get("code") for x in p.data["patches"]) else "."))
    elif o.command == "map":
        print(f"{p.import_map(o.file)} functions imported. Run `make` to use them.")
    return 0
