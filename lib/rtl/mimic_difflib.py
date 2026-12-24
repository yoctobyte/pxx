# SPDX-License-Identifier: 0BSD
"""difflib for Nil Python: matching blocks, close matches and diffs."""

__all__ = ["get_close_matches", "ndiff", "restore", "SequenceMatcher", "Differ", "IS_CHARACTER_JUNK",
           "IS_LINE_JUNK", "context_diff", "unified_diff", "diff_bytes", "Match"]


class Match:
    def __init__(self, a, b, size):
        self.a = a
        self.b = b
        self.size = size

    def __iter__(self):
        return iter((self.a, self.b, self.size))

    def __len__(self):
        return 3

    def __getitem__(self, i):
        return (self.a, self.b, self.size)[i]

    def __eq__(self, other):
        return tuple(self) == tuple(other)

    def __lt__(self, other):
        return tuple(self) < tuple(other)

    def __hash__(self):
        return hash((self.a, self.b, self.size))

    def __repr__(self):
        return "Match(a=%r, b=%r, size=%r)" % (self.a, self.b, self.size)


def _ratio(matches, length):
    return 2.0 * matches / length if length else 1.0


class SequenceMatcher:
    def __init__(self, isjunk=None, a="", b="", autojunk=True):
        self.isjunk = isjunk
        self.a = None
        self.b = None
        self.autojunk = autojunk
        self.b2j = {}
        self.bjunk = set()
        self.bpopular = set()
        self.fullbcount = None
        self.matching_blocks = None
        self.opcodes = None
        self.set_seqs(a, b)

    def set_seqs(self, a, b):
        self.set_seq1(a)
        self.set_seq2(b)

    def set_seq1(self, a):
        if a is self.a:
            return
        self.a = a
        self.matching_blocks = None
        self.opcodes = None

    def set_seq2(self, b):
        if b is self.b:
            return
        self.b = b
        self.matching_blocks = None
        self.opcodes = None
        self.fullbcount = None
        self._index()

    def _index(self):
        """Where in b each element is; without junk, and without what is everywhere."""
        b2j = {}
        i = 0
        for x in self.b:
            at = b2j.get(x)
            if at is None:
                b2j[x] = [i]
            else:
                at.append(i)
            i += 1
        junk = set()
        if self.isjunk is not None:
            for x in b2j:
                if self.isjunk(x):
                    junk.add(x)
            for x in junk:
                del b2j[x]
        popular = set()
        n = len(self.b)
        if self.autojunk and n >= 200:
            most = n // 100 + 1
            for x, at in b2j.items():
                if len(at) > most:
                    popular.add(x)
            for x in popular:
                del b2j[x]
        self.b2j = b2j
        self.bjunk = junk
        self.bpopular = popular

    def find_longest_match(self, alo=0, ahi=None, blo=0, bhi=None):
        a = self.a
        b = self.b
        b2j = self.b2j
        junk = self.bjunk
        if ahi is None:
            ahi = len(a)
        if bhi is None:
            bhi = len(b)
        ba = alo
        bb = blo
        size = 0
        # ends[j]: how long the match is that ends at a[i], b[j]
        ends = {}
        for i in range(alo, ahi):
            now = {}
            for j in b2j.get(a[i], ()):
                if j < blo:
                    continue
                if j >= bhi:
                    break
                k = ends.get(j - 1, 0) + 1
                now[j] = k
                if k > size:
                    ba = i - k + 1
                    bb = j - k + 1
                    size = k
            ends = now
        # what is popular but not junk widens it, then junk next to it
        for wanted in (False, True):
            while ba > alo and bb > blo and (b[bb - 1] in junk) == wanted and a[ba - 1] == b[bb - 1]:
                ba -= 1
                bb -= 1
                size += 1
            while (ba + size < ahi and bb + size < bhi and (b[bb + size] in junk) == wanted
                   and a[ba + size] == b[bb + size]):
                size += 1
        return Match(ba, bb, size)

    def get_matching_blocks(self):
        if self.matching_blocks is not None:
            return self.matching_blocks
        la = len(self.a)
        lb = len(self.b)
        todo = [(0, la, 0, lb)]
        found = []
        while todo:
            alo, ahi, blo, bhi = todo.pop()
            m = self.find_longest_match(alo, ahi, blo, bhi)
            i = m.a
            j = m.b
            k = m.size
            if k:
                found.append((i, j, k))
                if alo < i and blo < j:
                    todo.append((alo, i, blo, j))
                if i + k < ahi and j + k < bhi:
                    todo.append((i + k, ahi, j + k, bhi))
        found.sort()
        # neighbours become one
        blocks = []
        i1 = 0
        j1 = 0
        k1 = 0
        for i, j, k in found:
            if i1 + k1 == i and j1 + k1 == j:
                k1 += k
            else:
                if k1:
                    blocks.append(Match(i1, j1, k1))
                i1 = i
                j1 = j
                k1 = k
        if k1:
            blocks.append(Match(i1, j1, k1))
        blocks.append(Match(la, lb, 0))
        self.matching_blocks = blocks
        return blocks

    def get_opcodes(self):
        if self.opcodes is not None:
            return self.opcodes
        out = []
        i = 0
        j = 0
        for m in self.get_matching_blocks():
            tag = ""
            if i < m.a and j < m.b:
                tag = "replace"
            elif i < m.a:
                tag = "delete"
            elif j < m.b:
                tag = "insert"
            if tag:
                out.append((tag, i, m.a, j, m.b))
            i = m.a + m.size
            j = m.b + m.size
            if m.size:
                out.append(("equal", m.a, i, m.b, j))
        self.opcodes = out
        return out

    def get_grouped_opcodes(self, n=3):
        codes = list(self.get_opcodes())
        if not codes:
            codes = [("equal", 0, 1, 0, 1)]
        if codes[0][0] == "equal":
            tag, i1, i2, j1, j2 = codes[0]
            codes[0] = (tag, max(i1, i2 - n), i2, max(j1, j2 - n), j2)
        if codes[-1][0] == "equal":
            tag, i1, i2, j1, j2 = codes[-1]
            codes[-1] = (tag, i1, min(i2, i1 + n), j1, min(j2, j1 + n))
        group = []
        for tag, i1, i2, j1, j2 in codes:
            if tag == "equal" and i2 - i1 > 2 * n:
                group.append((tag, i1, min(i2, i1 + n), j1, min(j2, j1 + n)))
                yield group
                group = []
                i1 = max(i1, i2 - n)
                j1 = max(j1, j2 - n)
            group.append((tag, i1, i2, j1, j2))
        if group and not (len(group) == 1 and group[0][0] == "equal"):
            yield group

    def ratio(self):
        return _ratio(sum([m.size for m in self.get_matching_blocks()]), len(self.a) + len(self.b))

    def quick_ratio(self):
        if self.fullbcount is None:
            count = {}
            for x in self.b:
                count[x] = count.get(x, 0) + 1
            self.fullbcount = count
        left = dict(self.fullbcount)
        matches = 0
        for x in self.a:
            k = left.get(x, 0)
            left[x] = k - 1
            if k > 0:
                matches += 1
        return _ratio(matches, len(self.a) + len(self.b))

    def real_quick_ratio(self):
        la = len(self.a)
        lb = len(self.b)
        return _ratio(min(la, lb), la + lb)


def get_close_matches(word, possibilities, n=3, cutoff=0.6):
    if not n > 0:
        raise ValueError("n must be > 0: %r" % (n,))
    if not 0.0 <= cutoff <= 1.0:
        raise ValueError("cutoff must be in [0.0, 1.0]: %r" % (cutoff,))
    found = []
    s = SequenceMatcher()
    s.set_seq2(word)
    for x in possibilities:
        s.set_seq1(x)
        if s.real_quick_ratio() >= cutoff and s.quick_ratio() >= cutoff:
            r = s.ratio()
            if r >= cutoff:
                found.append((r, x))
    found.sort(reverse=True)
    return [x for r, x in found[:n]]


def IS_LINE_JUNK(line, pat=None):
    t = line.strip()
    return t == "" or t == "#"


def IS_CHARACTER_JUNK(ch, ws=" \t"):
    return ch in ws


def _range_unified(start, stop):
    first = start + 1
    n = stop - start
    if n == 1:
        return str(first)
    if n == 0:
        first -= 1
    return "%d,%d" % (first, n)


def _range_context(start, stop):
    first = start + 1
    n = stop - start
    if n == 0:
        first -= 1
    if n <= 1:
        return str(first)
    return "%d,%d" % (first, first + n - 1)


def _check(a, b, names):
    for seq in (a, b):
        if seq and not isinstance(seq[0], str):
            raise TypeError("lines to compare must be str, not %s (%r)" % (type(seq[0]).__name__, seq[0]))
    for x in names:
        if not isinstance(x, str):
            raise TypeError("all arguments must be str, not: %r" % (x,))


def unified_diff(a, b, fromfile="", tofile="", fromfiledate="", tofiledate="", n=3, lineterm="\n"):
    _check(a, b, (fromfile, tofile, fromfiledate, tofiledate, lineterm))
    started = False
    for group in SequenceMatcher(None, a, b).get_grouped_opcodes(n):
        if not started:
            started = True
            yield "--- " + fromfile + ("\t" + fromfiledate if fromfiledate else "") + lineterm
            yield "+++ " + tofile + ("\t" + tofiledate if tofiledate else "") + lineterm
        first = group[0]
        last = group[-1]
        yield "@@ -%s +%s @@%s" % (_range_unified(first[1], last[2]), _range_unified(first[3], last[4]), lineterm)
        for tag, i1, i2, j1, j2 in group:
            if tag == "equal":
                for line in a[i1:i2]:
                    yield " " + line
                continue
            if tag != "insert":
                for line in a[i1:i2]:
                    yield "-" + line
            if tag != "delete":
                for line in b[j1:j2]:
                    yield "+" + line


def context_diff(a, b, fromfile="", tofile="", fromfiledate="", tofiledate="", n=3, lineterm="\n"):
    _check(a, b, (fromfile, tofile, fromfiledate, tofiledate, lineterm))
    mark = {"insert": "+ ", "delete": "- ", "replace": "! ", "equal": "  "}
    started = False
    for group in SequenceMatcher(None, a, b).get_grouped_opcodes(n):
        if not started:
            started = True
            yield "*** " + fromfile + ("\t" + fromfiledate if fromfiledate else "") + lineterm
            yield "--- " + tofile + ("\t" + tofiledate if tofiledate else "") + lineterm
        first = group[0]
        last = group[-1]
        yield "***************" + lineterm
        yield "*** %s ****%s" % (_range_context(first[1], last[2]), lineterm)
        if any([g[0] in ("replace", "delete") for g in group]):
            for tag, i1, i2, j1, j2 in group:
                if tag != "insert":
                    for line in a[i1:i2]:
                        yield mark[tag] + line
        yield "--- %s ----%s" % (_range_context(first[3], last[4]), lineterm)
        if any([g[0] in ("replace", "insert") for g in group]):
            for tag, i1, i2, j1, j2 in group:
                if tag != "delete":
                    for line in b[j1:j2]:
                        yield mark[tag] + line


def diff_bytes(dfunc, a, b, fromfile=b"", tofile=b"", fromfiledate=b"", tofiledate=b"", n=3, lineterm=b"\n"):
    def text(s):
        return s.decode("ascii", "surrogateescape")
    for line in dfunc([text(x) for x in a], [text(x) for x in b], text(fromfile), text(tofile),
                      text(fromfiledate), text(tofiledate), n, text(lineterm)):
        yield line.encode("ascii", "surrogateescape")


class Differ:
    def __init__(self, linejunk=None, charjunk=None):
        self.linejunk = linejunk
        self.charjunk = charjunk

    def compare(self, a, b):
        out = []
        for tag, alo, ahi, blo, bhi in SequenceMatcher(self.linejunk, a, b).get_opcodes():
            if tag == "replace":
                self._replace(a, alo, ahi, b, blo, bhi, out)
            elif tag == "delete":
                self._dump("-", a, alo, ahi, out)
            elif tag == "insert":
                self._dump("+", b, blo, bhi, out)
            else:
                self._dump(" ", a, alo, ahi, out)
        return iter(out)

    def _dump(self, tag, x, lo, hi, out):
        for i in range(lo, hi):
            out.append(tag + " " + x[i])

    def _plain(self, a, alo, ahi, b, blo, bhi, out):
        # the shorter block first
        if bhi - blo < ahi - alo:
            self._dump("+", b, blo, bhi, out)
            self._dump("-", a, alo, ahi, out)
        else:
            self._dump("-", a, alo, ahi, out)
            self._dump("+", b, blo, bhi, out)

    def _rest(self, a, alo, ahi, b, blo, bhi, out):
        if alo < ahi and blo < bhi:
            self._plain(a, alo, ahi, b, blo, bhi, out)
        elif alo < ahi:
            self._dump("-", a, alo, ahi, out)
        elif blo < bhi:
            self._dump("+", b, blo, bhi, out)

    def _replace(self, a, alo, ahi, b, blo, bhi, out):
        """Each line of b with the most alike line of a nearby, if one is alike enough."""
        near = 10
        s = SequenceMatcher(self.charjunk)
        adone = alo
        bdone = blo
        for j in range(blo, bhi):
            mid = alo + (j - blo)
            lo = max(mid - near, adone)
            hi = min(mid + near + 1, ahi)
            if lo >= hi:
                break
            s.set_seq2(b[j])
            best = 0.74999
            bi = -1
            for i in range(lo, hi):
                s.set_seq1(a[i])
                if s.real_quick_ratio() > best and s.quick_ratio() > best:
                    r = s.ratio()
                    if r > best:
                        best = r
                        bi = i
            if bi < 0:
                continue
            self._rest(a, adone, bi, b, bdone, j, out)
            self._pair(a[bi], b[j], s, out)
            adone = bi + 1
            bdone = j + 1
        self._rest(a, adone, ahi, b, bdone, bhi, out)

    def _pair(self, x, y, s, out):
        if x == y:
            out.append("  " + x)
            return
        atags = ""
        btags = ""
        s.set_seqs(x, y)
        for tag, i1, i2, j1, j2 in s.get_opcodes():
            la = i2 - i1
            lb = j2 - j1
            if tag == "replace":
                atags += "^" * la
                btags += "^" * lb
            elif tag == "delete":
                atags += "-" * la
            elif tag == "insert":
                btags += "+" * lb
            else:
                atags += " " * la
                btags += " " * lb
        self._marked(x, y, atags, btags, out)

    def _marked(self, x, y, atags, btags, out):
        out.append("- " + x)
        t = self._keep(x, atags)
        if t:
            out.append("? " + t + "\n")
        out.append("+ " + y)
        t = self._keep(y, btags)
        if t:
            out.append("? " + t + "\n")

    def _keep(self, line, tags):
        # a tab in the line stays a tab, so that the marks line up
        out = ""
        for i in range(len(tags)):
            c = tags[i]
            out += line[i] if c == " " and line[i].isspace() else c
        return out.rstrip()


def ndiff(a, b, linejunk=None, charjunk=IS_CHARACTER_JUNK):
    return Differ(linejunk, charjunk).compare(a, b)


def restore(delta, which):
    if int(which) == 1:
        tag = "- "
    elif int(which) == 2:
        tag = "+ "
    else:
        raise ValueError("unknown delta choice (must be 1 or 2): %r" % which)
    for line in delta:
        if line[:2] == "  " or line[:2] == tag:
            yield line[2:]
