"""Finds the functions of a program that has no list of them, as is the case for almost every commercial game.

It reads the code from the start to the end. A function ends where the code cannot go on (a return, or a jump to another
function) and nothing before it jumps past that place. What follows is the next function. Calls, tables of `switch`
statements and branches that lead back settle the doubtful cases.
"""
import bisect

RETURN = 0x03E00008                                          # jr $ra
_NO_SPECIAL = {1, 5, 0x15, 0x1D, 0x1E, 0x1F, 0x35, 0x37, 0x39, 0x3D, 0x0E}
# Loads, stores and additions may use every register; only opcodes that do not exist tell data from code.
_NO_PRIMARY = {0x13, 0x1D, 0x30, 0x32, 0x34, 0x35, 0x38, 0x3A, 0x3C, 0x3D}


def _signed(value):
    return value - 0x10000 if value & 0x8000 else value


def valid(word):
    """False for a word that no compiler or assembler writes as an instruction of the main processor."""
    op = word >> 26
    if op == 0:
        code = word & 63
        if code in _NO_SPECIAL:
            return False
        if code in (0, 2, 3) and word >> 21 & 31:            # shifts leave this field empty
            return False
        if code in (8, 9) and word & 0x001F07C0 and code == 8:
            return False
        if code in (0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x2A, 0x2B, 0x2D, 0x2F, 4, 6, 7) and word & 0x7C0:
            return False
        return True
    if op == 1:
        return (word >> 16 & 31) in (0, 1, 2, 3, 8, 9, 10, 11, 12, 14, 16, 17, 18, 19, 24, 25)
    if op in (6, 7, 0x16, 0x17):                              # blez, bgtz
        return not word >> 16 & 31
    if op == 0x0F:                                            # lui
        return not word >> 21 & 31
    return op not in _NO_PRIMARY


def _branch(word):
    """True for the instructions that jump relative to their own place."""
    op = word >> 26
    return op in (4, 5, 6, 7, 20, 21, 22, 23) or (op == 1 and (word >> 16 & 31) in (0, 1, 2, 3, 16, 17, 18, 19)) or \
        (op in (16, 17, 18) and word >> 21 & 31 == 8)


def delays(word):
    """True when the instruction after this one still belongs to it."""
    return _branch(word) or word >> 26 in (2, 3) or (word >> 26 == 0 and word & 63 in (8, 9))


def _always(word):
    """b: a branch that compares a register with itself."""
    return word >> 26 in (4, 20) and (word >> 21 & 31) == (word >> 16 & 31) or \
        (word >> 26 == 1 and (word >> 16 & 31) in (1, 3) and not word >> 21 & 31)


def _prologue(word):
    return word >> 16 in (0x27BD, 0x67BD) and word & 0x8000   # addiu or daddiu $sp, $sp, -N


def code_end(words):
    """The index after the last instruction. Data often follows the code in the same part of the file."""
    last = quiet = 0
    count = len(words)
    for i in range(0, count, 64):
        block = words[i:i + 64]
        if RETURN in block:
            wrong = sum(not valid(w) for w in block)
            if last and wrong > 12 or (0x464C457F in words[last:i + 64]):       # a module of the other processor
                break
            last = i + 63 - list(reversed(block)).index(RETURN) + (len(block) - 64)
            quiet = 0
            continue
        wrong = sum(not valid(w) for w in block)
        longest = run = 0
        for w in block:
            run = 0 if w else run + 1
            longest = max(longest, run)
        quiet += 1 + (4 if wrong > 3 else 0) + (4 if longest > 8 else 0)
        if last and quiet > 256:
            break
    return min(last + 2, count) if last else count


def _returns(words, i):
    """True when the code after the call at i takes the return address back from the stack to return itself."""
    for word in words[i + 2:i + 12]:
        if _prologue(word) or word == RETURN:
            return False
        if word >> 16 in (0x8FBF, 0xDFBF, 0x7BBF):            # lw, ld or lq $ra, N($sp)
            return True
    return False


class _Reader:
    def __init__(self, lo, words, load, fixed):
        self.lo, self.words, self.load = lo, words, load
        self.end = len(words)
        self.fixed = fixed                                    # places that are certainly the start of a function
        self.order = sorted(fixed)
        self.final = set()                                    # functions that never come back, such as exit()
        self.jumps = set()                                    # functions reached by a jump instead of a call

    def _target(self, i):
        """The index that the j or jal at i goes to."""
        return ((((self.lo + i * 4) & 0xF0000000) | (self.words[i] & 0x3FFFFFF) << 2) - self.lo) >> 2

    def ended(self, i):
        """True when the code before i cannot run on into i."""
        k = i - 1
        while k > 0 and self.words[k] == 0 and i - k < 5:
            k -= 1
        for at in (k, k - 1):                                 # the delay slot may be empty or not
            if at >= 0:
                word = self.words[at]
                if word == RETURN or word >> 26 == 2 or _always(word) or (word >> 26 == 0 and word & 0x1FFFFF == 8):
                    return at + 2 <= i
                if word >> 26 == 3 and self._target(at) in self.final:
                    return at + 2 <= i
        return False

    def _leaves(self, begin, i, target):
        """True when the j at i goes to another function, not to another place in this one."""
        if not 0 <= target < self.end or target in self.fixed:
            return True
        near = range(max(begin, i - 6), min(i + 2, self.end))
        whole = any(_prologue(w) for w in self.words[begin:i])
        if whole and not any(self.words[k] >> 16 in (0x27BD, 0x67BD) and not self.words[k] & 0x8000 for k in near):
            return False                                      # the stack is still in use
        return self.ended(target) and valid(self.words[target])

    def _start_between(self, low, high):
        """True when a known function starts after `low` and not after `high`."""
        at = bisect.bisect_right(self.order, low)
        return at < len(self.order) and self.order[at] <= high

    def _table(self, begin, i):
        """The furthest target of the `switch` whose jump is at i, or None if that jump is not a switch."""
        high, places, bound = {}, [], None
        for k in range(max(begin, i - 48), i):
            word = self.words[k]
            op, rs, rt, low = word >> 26, word >> 21 & 31, word >> 16 & 31, word & 0xFFFF
            if op == 0x0F:
                high[rt] = low << 16
            elif op == 0x0B:
                bound = low
            elif op == 0x0C and not low & (low + 1):          # andi with 3, 7, 15 and so on
                bound = low + 1
            elif op in (9, 0x0D, 0x19) and rs in high:
                places.append((high[rs] | low) if op == 0x0D else high[rs] + _signed(low))
            elif op == 0 and word & 63 in (0x21, 0x2D):       # addu moves the upper half along with the index
                for source in (rs, rt):
                    if source in high:
                        high[word >> 11 & 31] = high[source]
            elif op in (0x23, 0x27) and rs in high:           # lw with the lower half in it
                places.append(high[rs] + _signed(low))
        for place in reversed(places):
            targets = []
            for n in range(bound if bound and bound <= 1024 else 1024):
                value = self.load(place + n * 4)
                if value is None or value & 3 or not self.lo + begin * 4 < value < self.lo + min(begin + 0x8000, self.end) * 4:
                    break
                if self._start_between(begin, (value - self.lo) >> 2):
                    break
                targets.append((value - self.lo) >> 2)
            if targets and (bound is None or len(targets) >= min(bound, 2)):
                return max(targets)
        return None

    def function(self, begin):
        """(end, furthest place that it jumps to, places before `begin` that it jumps to)."""
        words, limit = self.words, self.end
        reach = i = begin
        back = []
        while i < limit:
            if i > begin and i in self.fixed:
                while i - 1 > begin and words[i - 1] == 0 and not delays(words[i - 2]):
                    i -= 1                                    # empty words up to the next function
                return i, back
            word = words[i]
            op = word >> 26
            stop = False
            if word == RETURN:
                stop = True
            elif _branch(word):
                target = i + 1 + _signed(word & 0xFFFF)
                if target < begin:
                    back.append(target)
                elif not self._start_between(begin, target):
                    reach = max(reach, target)
                stop = _always(word)
            elif op == 2:                                     # j
                target = self._target(i)
                if target < begin or target > begin + 0x4000 or self._start_between(begin, target) or \
                        target > i and self._leaves(begin, i, target):
                    if 0 <= target < limit and self.ended(target):
                        self.jumps.add(target)
                else:
                    reach = max(reach, target)
                stop = True
            elif op == 0 and word & 0x1FFFFF == 8:            # jr with another register
                furthest = self._table(begin, i)
                if furthest is not None:
                    reach = max(reach, furthest)
                stop = True
            elif word == 0x42000018:                          # eret has no delay slot
                if i >= reach:
                    return i + 1, back
            elif op == 3 and i + 1 >= reach:                  # a call that never comes back
                j = i + 2
                while j < limit and words[j] == 0:
                    j += 1
                if self._target(i) in self.final or j < limit and _prologue(words[j]):
                    return i + 2, back
            if stop and i + 1 >= reach:
                return min(i + 2, limit), back
            i += 1
        return limit, back


def _sweep(reader, end):
    words, fixed = reader.words, reader.fixed
    found = []
    i = 0
    while i < end:
        while i < end and words[i] == 0 and i not in fixed:
            i += 1
        if i >= end:
            break
        stop, back = reader.function(i)
        # A piece that jumps back into the function before it belongs to that function.
        if found and i not in fixed and any(found[-1][0] < target for target in back):
            found[-1][1] = stop
        else:
            found.append([i, stop])
        i = max(stop, i + 1)
    return found


def functions(lo, words, load, known):
    """[(start, end)] of the code at `lo`. `load` reads a word of the program, `known` are starts that are certain."""
    end = code_end(words)
    words = words[:end]
    fixed = {(a - lo) >> 2 for a in known if lo <= a < lo + end * 4}
    base = lo & 0xF0000000
    for i, word in enumerate(words):
        if word >> 26 == 3:
            target = ((base | (word & 0x3FFFFFF) << 2) - lo) >> 2
            if 0 <= target < end and valid(words[target]):
                fixed.add(target)
    calls = {}
    for i, word in enumerate(words):
        if word >> 26 == 3:
            calls.setdefault(((base | (word & 0x3FFFFFF) << 2) - lo) >> 2, []).append(i)
    final = set()
    for _ in range(6):                                        # each round knows more than the one before
        reader = _Reader(lo, words, load, fixed)
        reader.final = final
        found = _sweep(reader, end)
        ends = {stop for _, stop in found}
        more = {target for target, sites in calls.items()
                if any(site + 2 in ends for site in sites)
                and not any(_returns(words, site) for site in sites)}
        if reader.jumps <= fixed and more <= final:
            break
        fixed |= reader.jumps
        final |= more
    result = []
    for start, stop in found:
        code = words[start:stop]
        if start in fixed or sum(not valid(w) for w in code) * 20 <= len(code):
            result.append((lo + start * 4, lo + stop * 4))
    return result, lo + end * 4
