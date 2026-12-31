"""Command line: `python ee2native.py` opens the app, other commands do one step."""
import argparse
import sys

from . import __version__, engine
from .jobs import JobError, run_here


def _address(text):
    return int(text, 16)


def main(argv=None):
    parser = argparse.ArgumentParser(prog="ee2native", description="Reverse engineer, decompile and recompile PS2 "
                                     "programs into native PC ports. Without a command, the app opens in your browser.")
    parser.add_argument("--version", action="version", version=f"EE2Native {__version__}")
    commands = parser.add_subparsers(dest="command", metavar="command")

    def command(name, text, *arguments):
        sub = commands.add_parser(name, help=text, description=text)
        for names, options in arguments:
            sub.add_argument(*names, **options)
        return sub
    project = (("project",), {"help": "project name, as `list` shows it"})
    address = (("address",), {"type": _address, "help": "hexadecimal address"})

    command("app", "open the app (the default)",
            (("--port",), {"type": int, "default": 0, "help": "port number (default: any free one)"}),
            (("--no-browser",), {"action": "store_true", "help": "only print the address"}))
    command("setup", "download and build the engine",
            (("--latest",), {"action": "store_true", "help": "newest PS2Recomp instead of the tested version"}))
    command("doctor", "show what this computer has and what is missing")
    command("list", "list projects")
    command("new", "create a project from a disc image, a folder or a program file",
            (("source",), {}), (("--name",), {"default": ""}),
            (("--make",), {"action": "store_true", "help": "also analyse, recompile and build it"}))
    command("make", "analyse, recompile and build", project)
    command("run", "run the port", project, (("--seconds",), {"type": int, "help": "stop after this long"}),
            (("--autoplay",), {"action": "store_true", "help": "press Start and Cross in turn"}))
    command("autofix", "run, apply fixes and repeat", project, (("--rounds",), {"type": int, "default": 12}),
            (("--seconds",), {"type": int, "default": 20}))
    command("functions", "list functions", project, (("search",), {"nargs": "?", "default": ""}))
    command("asm", "show the assembly of a function", project, address)
    command("c", "show the decompiled C of a function", project, address)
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
        return _run(options)
    except JobError as error:
        sys.exit(f"ERROR: {error}")


def _run(o):
    from .project import Project, list_projects
    if o.command in (None, "app"):
        from .server import serve
        return serve(getattr(o, "port", 0), not getattr(o, "no_browser", False))
    if o.command == "doctor":
        for item in engine.check():
            mark = "ok     " if item["ok"] else "MISSING" if item["required"] else "missing"
            print(f"{mark}  {item['name']}. {item['why']}" + (f"  Install: {item['hint']}"
                                                             if not item["ok"] and item["hint"] else ""))
        for key, value in engine.status().items():
            print(f"{key}: {value if isinstance(value, str) else 'ready' if value else 'not set up'}")
        return 0
    if o.command == "setup":
        run_here("Setup", lambda job: engine.setup(job, o.latest))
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
    jobs = {"make": p.make, "decompile": p.decompile_all,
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
