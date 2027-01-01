"""Runs m2c over many functions in one process: JSON lines in, JSON lines out."""
import contextlib
import io
import json
import os
import sys
import tempfile


def decompile(assembly, folder):
    """C code for one function. `folder` is for a temporary file."""
    from m2c import main as m2c
    source = os.path.join(folder, "function.s")
    with open(source, "w", encoding="utf-8") as handle:
        handle.write(assembly)
    text, errors = io.StringIO(), io.StringIO()
    try:
        with contextlib.redirect_stdout(text), contextlib.redirect_stderr(errors):
            m2c.run(m2c.parse_flags(["--target", "mipsee-gcc-c", "--valid-syntax", source]))
        result = text.getvalue()
    except (Exception, SystemExit) as error:  # one odd function must not end the rest
        result = text.getvalue() + f"\n/* Decompilation failure: {type(error).__name__}: {error} */\n"
    return result.replace(source, "the assembly").strip() + "\n"


if __name__ == "__main__":
    sys.path.insert(0, sys.argv[1])
    sys.setrecursionlimit(6000)
    out = os.fdopen(os.dup(1), "w", encoding="utf-8")
    with tempfile.TemporaryDirectory() as temporary:
        for line in sys.stdin:
            item = json.loads(line)
            out.write(json.dumps({"addr": item["addr"], "c": decompile(item["asm"], temporary)}) + "\n")
            out.flush()
