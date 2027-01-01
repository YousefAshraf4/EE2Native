"""Turns the output of a running port into problems with suggested fixes."""
import re

_HEX = r"0x([0-9a-fA-F]+)"
_BEAT = re.compile(rf"\[ee2n:beat\] pc={_HEX} ra={_HEX} frames=(\d+) picture=(\d) thread=(-?\d+) wait=(\d+)")
_MISSING = re.compile(rf"\[guest-branch:missing-target\] kind=(\w+).*? source={_HEX} target={_HEX}.*? ra={_HEX}")
_STUB = re.compile(rf"Unimplemented PS2 stub called\. name=(\S+) PC={_HEX}, RA={_HEX}")
_SYSCALL = re.compile(rf"Unimplemented PS2 syscall called\. PC={_HEX}, RA={_HEX}.*Chosen={_HEX}")
_RPC = re.compile(rf"\[IOP/RPC trace:unhandled\] sid={_HEX} rpc={_HEX} pc={_HEX}")
_LBN = re.compile(rf"sceCdRead unresolved LBN {_HEX}")
_INTERPRETED = re.compile(rf"\[code\] interpreting {_HEX}, (not translated|loaded by the game)(?:, copy (\d+))?")
_PROGRAM = re.compile(r"\[exec\] (?:loaded|starting) (?!the program at )(.+)")
_NO_PROGRAM = re.compile(r"\[exec\] there is no program (.+)")
_VU = re.compile(rf"\[VU([01])\] (.+?)\s*$")
_EXCEPTION = re.compile(r"Error during program execution: (.+)|\[terminate\] std::exception: (.+)|\[ee2n\] fatal: (.+)")

_CRASH = re.compile(rf"\[ee2n:crash\] (.+), game code at {_HEX}")

STALL_SECONDS = 6


class Triage:
    """Feed it lines while the port runs; ask for the report at any time."""

    def __init__(self, program, stub_address=None):
        self.program = program
        self.stub_address = stub_address or (lambda name: None)
        self.problems = {}
        self.picture = 0
        self.frames = 0
        self.beats = []                  # (pc, ra) of the last seconds
        self.running = False
        self.exit_code = None
        self.crash = None                # (what happened, where in the game's code)
        self.loaded = []                 # (address, memory copy) of code that is not in the main program
        self.programs = []               # files of other programs that the game loaded
        self.new_code = 0                # how many functions of all that are not translated yet

    def _add(self, key, kind, title, detail, fixes=(), auto=False):
        found = self.problems.get(key)
        if found:
            found["count"] += 1
            return
        self.problems[key] = {"kind": kind, "title": title, "detail": detail, "fixes": list(fixes), "auto": auto,
                              "count": 1}

    def line(self, text):
        """Returns False for lines only the tool needs."""
        beat = _BEAT.search(text)
        if beat:
            self.beats.append((int(beat[1], 16), int(beat[2], 16)))
            del self.beats[:-30]
            self.frames = int(beat[3])
            self.picture = max(self.picture, int(beat[4]))
            return False
        if "INFO: FILEIO:" in text or not text:               # the picture the tool takes every second
            return False
        if "[ee2n] running" in text:
            self.running = True
        crash = _CRASH.search(text)
        if crash and not self.crash:
            self.crash = crash[1], int(crash[2], 16)
        name = self.program.describe
        match = _MISSING.search(text)
        if match:
            source, target = int(match[2], 16), int(match[3], 16)
            if self.program.in_code(target):
                self._add(("missing", target), "missing", f"Code at 0x{target:08X} was not translated",
                          f"{name(source)} jumps to {name(target)}, which the recompiler did not see as a place to "
                          "enter. Adding it and recompiling fixes this.",
                          [{"kind": "entry", "addr": target, "label": "Add this entry point"}], auto=True)
            else:
                caller = self.program.function_at(source)
                self._add(("wild", source), "wild", f"Jump out of the program, to 0x{target:08X}",
                          f"{name(source)} jumps to an address with no program code. An earlier problem probably left "
                          "a bad pointer.",
                          self._skips(caller))
        match = _INTERPRETED.search(text)
        if match and match[2] == "not translated":
            target = int(match[1], 16)
            self._add(("missing", target), "missing", f"Code at 0x{target:08X} runs slowly",
                      f"The recompiler did not see {name(target)} as a place to enter, so the port interprets it "
                      "instead. That works, but it is much slower. Adding it and recompiling makes it fast.",
                      [{"kind": "entry", "addr": target, "label": "Add this entry point"}]
                      if self.program.in_code(target) else [], auto=True)
        elif match:
            self.loaded.append((int(match[1], 16), int(match[3] or 0)))
        match = _PROGRAM.search(text)
        if match and match[1] not in self.programs:
            self.programs.append(match[1])
        match = _NO_PROGRAM.search(text)
        if match:
            self._add(("exec", match[1]), "disc", f"The game wants to start {match[1]}, which is not there",
                      "It goes on without that program. Make the project from the whole disc, not from one file of it.")
        match = _VU.search(text)
        if match:
            self._add(("vu", match[2][:40]), "vu", f"Vector unit {match[1]} could not run a program",
                      f"The engine says: {match[2]}. Parts of the picture may be missing.")
        match = _STUB.search(text)
        if match:
            address = self.stub_address(match[1])
            caller = int(match[3], 16)
            self._add(("stub", match[1]), "stub", f"{match[1]} is not supported yet",
                      f"{name(caller)} calls the PS2 library function {match[1]}, which the engine does not have, "
                      "so the port stopped there. Skipping it often gets a game further.",
                      [{"kind": "ret0", "addr": address, "label": f"Skip {match[1]} (answer 0)"},
                       {"kind": "ret1", "addr": address, "label": "Skip it (answer 1)"}] if address else [])
        match = _SYSCALL.search(text)
        if match:
            self._add(("syscall", match[3]), "syscall", f"System call 0x{match[3]} is not supported yet",
                      f"Called near {name(int(match[2], 16))}. The engine answered 0 and went on.")
        match = _RPC.search(text)
        if match:
            self._add(("rpc", match[1], match[2]), "rpc", f"No answer from sound/input processor service 0x{match[1]}",
                      f"The game asked the PS2's second processor (service 0x{match[1]}, request {int(match[2], 16)}) "
                      f"from {name(int(match[3], 16))}. If the port waits there, skip the function that asks.")
        if "could not open a window with OpenGL" in text:
            self._add(("window",), "window", "This computer could not open a window with OpenGL 3.3",
                      "The port needs a screen and a graphics driver with OpenGL 3.3. Install the driver from the "
                      "maker of the graphics card. Over Remote Desktop, start the port on the computer itself.")
        if _LBN.search(text):
            self._add(("lbn",), "disc", "The game reads the disc directly",
                      "This needs the disc image. Create the project from the .iso instead of a folder or program file.")
        match = _EXCEPTION.search(text)
        if match:
            message = next(g for g in match.groups() if g)
            if not message.startswith("Unimplemented PS2 stub"):
                self._add(("exception", message[:80]), "crash", "The port stopped with an error", message)
        return True

    def _skips(self, function, extra=()):
        fixes = list(extra)
        if function and self.can_skip(function[0]):
            fixes.append({"kind": "ret0", "addr": function[0],
                          "label": f"Skip {self.program.name(function[0])}"})
        return fixes

    def can_skip(self, start):
        """Never skip the start-up code or what it calls: that is the program itself."""
        entry = self.program.function_at(self.program.entry)
        return not entry or (start != entry[0] and entry[0] not in self.program.callers(start))

    def stall(self):
        """The function the port has been stuck in, when nothing has appeared on screen."""
        recent = self.beats[-STALL_SECONDS:]
        if len(recent) < STALL_SECONDS or self.picture == 2:
            return None
        places = {self.program.function_at(pc) for pc, _ in recent}
        if len(places) != 1 or None in places:
            return None
        function = places.pop()
        callers = {self.program.function_at(ra) for _, ra in recent} - {None, function}
        return function, sorted(callers)

    def report(self):
        problems = [dict(p) for p in self.problems.values()]
        if self.loaded:
            first = min(addr for addr, _ in self.loaded)
            others = " and ".join(re.split(r"[\\/]", path)[-1] for path in self.programs)
            problems.append({
                "kind": "overlay", "title": f"The game loads {others}" if others else "The game loads more code while it runs",
                "detail": f"The port met code at 0x{first:08X} that is not in the main program, and interpreted it. That "
                          "works, but it is much slower. "
                          + ("EE2Native kept the code. Build the port again to translate it." if self.new_code else
                             "EE2Native could not find functions in it."),
                "fixes": [],
                "auto": bool(self.new_code), "count": len(self.loaded)})
        stuck = self.stall()
        if stuck:
            function, callers = stuck
            fixes = self._skips(function)
            for caller in callers:
                fixes = self._skips(caller, fixes)
            problems.insert(0, {
                "kind": "stall", "title": f"The port waits in {self.program.name(function[0])}",
                "detail": "It has stayed in this function for several seconds with nothing on screen. It is probably "
                          "waiting for hardware or a service that does not answer. Skipping the function that waits "
                          "often gets past it.",
                "fixes": fixes, "auto": bool(fixes), "count": 1})
        if self.exit_code not in (None, 0) and ("window",) not in self.problems:
            what, where = self.crash or (f"code {self.exit_code}", self.beats[-1][0] if self.beats else 0)
            where = self.program.describe(where) if where else "the start"
            problems.append({"kind": "crash", "title": f"The port crashed ({what})",
                             "detail": f"Last seen in {where}. The end of the log has the details.",
                             "fixes": [], "auto": False, "count": 1})
        return {"picture": self.picture, "frames": self.frames, "running": self.running, "problems": problems}
