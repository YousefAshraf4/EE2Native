"""R5900 disassembly, for reading and as input for the decompiler."""
import re

from . import engine  # noqa: F401  (it adds the folder that setup installs into)

try:
    import rabbitizer
except ImportError:                  # installed by setup
    rabbitizer = None
else:
    # The PS2's compilers pass eight arguments in registers: $a0 to $a7.
    rabbitizer.config.regNames_gprAbiNames = rabbitizer.Abi.N32

_LOADS = {0x1A, 0x1B, 0x1E, 0x1F} | set(range(0x20, 0x40))


def available():
    return rabbitizer is not None


def _signed(value):
    return value - 0x10000 if value & 0x8000 else value


def _symbol(program, addr):
    if addr in program.data_names:
        return re.sub(r"\W", "_", program.data_names[addr])
    if addr in program.base_names:
        return re.sub(r"\W", "_", program.name(addr))
    return ("STR_" if addr in program.string_at else "D_") + f"{addr:08X}"


def function_lines(program, start, end):
    """[{addr, word, text, note, target, label}] for one function."""
    if rabbitizer is None:
        raise RuntimeError("The disassembler is not installed yet. Run setup first.")
    words = [program.elf.word(a) for a in range(start, end, 4)]
    lines, labels = [], set()
    upper = {}
    for i, word in enumerate(words):
        addr = start + i * 4
        if word is None:
            break
        ins = rabbitizer.Instruction(word, vram=addr, category=rabbitizer.InstrCategory.R5900)
        ins.flag_r5900DisasmAsData = rabbitizer.TrinaryValue.FALSE
        op, rs, rt, low = word >> 26, word >> 21 & 31, word >> 16 & 31, word & 0xFFFF
        entry = {"addr": addr, "word": word, "text": "", "note": "", "target": None, "hi": None, "lo": None}
        override = None
        if not ins.isValid():
            entry["text"] = f".word 0x{word:08X}"
            lines.append(entry)
            continue
        if op == 3 or op == 2:
            target = (addr & 0xF0000000) | (word & 0x3FFFFFF) << 2
            entry["target"] = target
            if op == 2 and start <= target < end:
                labels.add(target)
                override = f".L{target:08X}"
            else:
                override = re.sub(r"\W", "_", program.name(target))
        elif ins.isBranch():
            target = ins.getBranchVramGeneric()
            entry["target"] = target
            if start <= target < end:
                labels.add(target)
            override = f".L{target:08X}"
        elif op == 0x0F:
            upper[rt] = (low << 16, i)
        elif (op in (8, 9, 0x0D) or op in _LOADS):
            held = upper.get(rs)
            addr_to = None
            if held:
                addr_to = (held[0] | low) if op == 0x0D else (held[0] + _signed(low)) & 0xFFFFFFFF
            elif rs == 28 and program.gp:
                addr_to = (program.gp + _signed(low)) & 0xFFFFFFFF
            if addr_to is not None and program.elf.loaded(addr_to):
                entry["target"] = addr_to
                if held:
                    entry["lo"] = addr_to
                    lines[held[1]].setdefault("uses", []).append(addr_to)
                text = program.string_at.get(addr_to)
                entry["note"] = (f'"{text[:60]}"' if text else _symbol(program, addr_to)).replace("\n", "\\n")
            if op in (8, 9, 0x0D):
                upper.pop(rt, None)
        else:
            upper.pop(word >> 11 & 31, None)
        entry["text"] = re.sub(r"\s+", " ", ins.disassemble(immOverride=override) if override else ins.disassemble())
        lines.append(entry)
    for line in lines:
        line["label"] = line["addr"] in labels
    return lines


def _jump_tables(program, lines, start, end):
    """Finds switch tables used by `jr $reg`: {table address: [targets]}."""
    if not any(l["word"] >> 26 == 0 and l["word"] & 63 == 8 and l["word"] >> 21 & 31 != 31 for l in lines):
        return {}
    tables = {}
    for addr in sorted({l["lo"] for l in lines if l.get("lo")}):
        if addr & 3 or program.in_code(addr):
            continue
        targets = []
        while len(targets) < 1024 and (not targets or addr + len(targets) * 4 not in tables):
            value = program.elf.word(addr + len(targets) * 4)
            if value is None or value & 3 or not start <= value < end:
                break
            targets.append(value)
        if len(targets) >= 2:
            tables[addr] = targets
    return tables


def _for_decompiler(lines, index, text):
    """Rewrites the few instructions the decompiler has no word for into ones it has."""
    # An unaligned 64-bit access is a pair of instructions; it reads as one plain access.
    if re.match(r"[ls]dl \$", text):
        return "nop"
    text = re.sub(r"^([ls])dr (?=\$)", r"\1d ", text)
    if text.startswith("syscall"):
        number = "unknown"
        for line in lines[max(0, index - 4):index]:
            word = line["word"]
            if word >> 16 == 0x2403:                         # addiu $v1, $zero, number
                value = _signed(word & 0xFFFF)
                number = f"{value}" if value >= 0 else f"i{-value}"
        return f"jal syscall_{number}\nnop"
    if text in ("ei", "di"):
        return f"jal __{text}\nnop"
    return text


def assembly(program, start, end, for_decompiler=False):
    """One function as assembler source."""
    lines = function_lines(program, start, end)
    tables = _jump_tables(program, lines, start, end)
    labels = {line["addr"] for line in lines if line["label"]}
    for targets in tables.values():
        labels.update(targets)
    name = re.sub(r"\W", "_", program.name(start))
    out = []
    if tables:
        out.append(".section .rodata")
        for addr, targets in sorted(tables.items()):
            out.append(f"glabel jtbl_{addr:08X}")
            out.extend(f".word .L{t:08X}" for t in targets)
    strings = sorted({l["lo"] for l in lines if l.get("lo") in program.string_at and l["lo"] not in tables})
    if strings:
        if not tables:
            out.append(".section .rodata")
        for addr in strings:
            text = program.string_at[addr].replace("\\", "\\\\").replace('"', '\\"')
            text = text.replace("\n", "\\n").replace("\r", "\\r").replace("\t", "\\t")
            out += [f"glabel STR_{addr:08X}", f'.asciz "{text}"', ".balign 4"]
    out += [".section .text", f"glabel {name}"]

    def symbol(addr):
        return f"jtbl_{addr:08X}" if addr in tables else _symbol(program, addr)

    for index, line in enumerate(lines):
        if line["addr"] in labels and line["addr"] != start:
            out.append(f".L{line['addr']:08X}:")
        text = line["text"]
        uses = line.get("uses")
        if uses:
            text = re.sub(r"0x[0-9A-Fa-f]+$", f"%hi({symbol(uses[0])})", text)
        elif line.get("lo") is not None:
            text = re.sub(r"-?(?:0x[0-9A-Fa-f]+|\d+)(\(\$\w+\))?$",
                          lambda m: f"%lo({symbol(line['lo'])})" + (m.group(1) or ""), text)
        if for_decompiler:
            text = _for_decompiler(lines, index, text)
        out.append(f"/* {line['addr']:08X} */ {text}")
    return "\n".join(out) + "\n"
