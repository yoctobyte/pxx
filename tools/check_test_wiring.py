#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""check_test_wiring.py — a file in test/ is not a test until a rule runs it.

TWO CENSUSES, AND THEY ASK DIFFERENT QUESTIONS. The original one is over test
SUBJECTS (SUBJECT_EXT below -- read the tuple, not this list) and asks whether a build
rule reaches them. The second, added 2026-09-06, is over test RUNNERS -- the
`.sh` scripts under test/ -- and asks whether ANY file that could invoke one
names it at all. A runner is not a subject and was structurally invisible to the
first census: `check_nilpy_objlocal.sh` sat in test/wasm/ invoked by nothing --
not check_all.sh, not the Makefile, not any script -- so the regression guard
for a leak fixed hours earlier never ran, and the suite printed green one check
smaller than its own directory. Found by a file count and a PASS count
disagreeing by one; this check makes that arithmetic automatic. See
"THE OUTER MEMBER: A GUARD THAT IS NEVER REACHED" in debugging-playbook.md.

Writing a test and confirming it passes are both true, and neither makes it
covered. The only fact that establishes "this is gated" is a build rule
referencing the file — and `test-core` / `test-nilpy` both ENUMERATE their
tests rather than globbing, so a new file is gated only if someone also edited
the Makefile. Two confirmed cases landed with a passing test and no rule; one
sat ungated for two weeks with a `Gate:` line and an `.expected` beside it.

Both were caught by eye. This converts the class from "someone notices" to
"the check notices" (feature-t-fail-when-a-test-file-is-wired-into-no-build-rule).

WHAT COUNTS AS WIRED: the file's path appears in the Makefile, or in a script
under tools/ that a Makefile rule invokes. The second is why a bare grep of the
Makefile is not enough — whole suites (conformance batteries, the corpus
runners) are driven by a script that enumerates its own inputs.

EXEMPTIONS live in test/UNWIRED.txt, one `<path>  <reason>` per line. An
exemption without a reason is refused: an unexplained exemption is the same
invisible-work problem one level down, and this checker exists to remove exactly
that.

Exit 0 = every test file is wired or explained; 1 = at least one is neither.
"""

import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
EXEMPT = os.path.join(ROOT, "test", "UNWIRED.txt")

# FILES THAT ARE *ABOUT* THIS CHECK ARE NOT EVIDENCE FOR IT. Both scans exclude
# them, and the reason is one the tool already states about everyone else: a
# devtest that lists test paths as DATA mentions them exactly like a runner that
# executes them, which is why `tools/check_test_wiring_devtest.py:17` is graded
# ADVISORY when it turns up as the only reference to csqlite_file_probe.c.
#
# It is not merely advisory when it is THIS check's own devtest, because the
# fixtures are built from the real citations: naming test/wasm/objlocal_slice.npy
# in a docstring -- to record that the file pointed BACK at its own runner -- was
# enough to credit that .npy as wired and move it out of the parked bucket, and
# naming test/manual/try_synapse_compile.sh made its own correct exemption read
# as stale. Both measured while writing the runner census. Derived rather than
# spelled so a rename does not silently re-open it.
_SELF = os.path.basename(__file__)
_SELF_DOCS = (_SELF, _SELF[:-3] + "_devtest.py")

# Extensions that are SUBJECTS of a test run. `.expected` is deliberately not
# here: it is an assertion belonging to a subject, and it is checked through its
# sibling instead, so a missing pair reports once rather than twice.
# .bas and .rs added 2026-09-22 (frankb-8e, Track A -- T owns this tool; both
# are tightenings with a measured population of ZERO new failures, which is
# what makes them fixes rather than tickets). Each was structurally invisible
# to this census for as long as its tests have existed -- the census's own
# founding failure, "the suite printed green one check smaller than its own
# directory", in a second guise.
#
# I FIXED .bas FIRST AND SAID "THE GAP WAS .bas", HAVING MEASURED ONLY .bas.
# That is the quantifier error: the extension I had tripped over, asserted as
# the extent of the problem. One census of what actually lands under test/
# (git log --diff-filter=A --name-only, 30 days) answered it and the answer was
# bigger: .rs 30 files with 27 Makefile compile sites, and .py 140 files. .bas
# was 7 -- the smallest of the three, found first only because I happened to
# add one.
#
# THE .rs BREAKDOWN, CORRECTED BY frankz-e5 THE SAME DAY: 30 = 26 top-level
# test_rust_*.rs + 4 under test/rust_unity/. I had written "thirty top-level",
# and the number came from `git ls-files 'test/*.rs' | grep -c '/'` -- a filter
# that CANNOT FAIL, because every path it is given begins with `test/` and so
# contains a slash by construction. It returned the total and I read it as a
# partition. The spelling that answers the question is
# `grep -vc '^test/[^/]*/'`. Recorded here rather than silently repaired
# because it is the third instance in one day of a query whose pattern is
# guaranteed to match, and the number it produced looked exactly like an
# answer.
#
# .py IS A REAL GAP AND IS DELIBERATELY NOT HERE, because adding it is not a
# tightening. Measured by doing it: 55 files land in the unwired report, and
# every one is a false positive -- __init__.py, which no module name can match
# because consumed_by keys on a basename STEM, and dotted submodules like
# platform/_gl.py imported as platform._gl. The report is already careful about
# this class in its own words (reporting real wiring "would train people to
# ignore the check, which costs more than the gaps it finds"), so shipping 55
# of them would break the tool in the way it was designed not to break.
# It needs package-aware resolution first:
# bug-t-the-wiring-census-cannot-see-a-python-package-so-py-stays-uncensused
#
# Counts at the time of the change: 4321 -> 4328 (.bas) -> 4358 (.rs), rc=0
# throughout, nothing reddened, nothing was uncovered. That is why nobody was
# ever bitten and why nobody found it: a latent census gap produces no victim
# until someone adds the first unwired file of that extension.
SUBJECT_EXT = (".pas", ".npy", ".c", ".lua", ".fth", ".bas", ".rs")

# Directories under test/ that are inputs to a suite rather than test subjects:
# a conformance corpus enumerates its own members, and a fixture is data.
SKIP_DIRS = ("test/pascal-conformance/", "test/c-conformance/", "test/fixtures/",
             "test/cjson/", "test/quickjs/", "test/lua/", "test/nilpy-stack/")


# Folders whose presence means a ticket is still open. `working/` counts: a
# ticket held right now is as live as one in the queue.
_OPEN_DIRS = ("urgent", "working", "unfinished", "backlog", "backlog_new",
              "blocked")
_CLOSED_DIRS = ("done", "rejected", "decided")


def _ticket_state(slug):
    """'open' | 'closed' | 'missing' — where a ticket slug lives on the board."""
    base = os.path.join(ROOT, "devdocs", "progress")
    for d in _OPEN_DIRS:
        if os.path.exists(os.path.join(base, d, slug + ".md")):
            return "open"
    for d in _CLOSED_DIRS:
        if os.path.exists(os.path.join(base, d, slug + ".md")):
            return "closed"
    return "missing"


def read_exemptions():
    """({path: reason}, bad, {path: (slug, reason)}).

    A line with no reason is fatal, not ignored.

    TWO KINDS OF ENTRY, and conflating them is what this split fixes:

      <path>  <reason>
          A true EXEMPTION. "Nothing runs it" is the correct END STATE and the
          reason says why -- a helper unit reached through a wired subject, say.

      <path>  parked:<ticket-slug> <reason>
          A PARK. Nothing runs it *here*, *yet*, and a live ticket owns that.
          This is not an exemption and must not become one: the checker refuses
          the park once the ticket closes, so the files come back into the
          census the moment their owner is done rather than staying hidden
          forever behind a sentence nobody re-reads.

    A path ending in `/` covers everything beneath it. That is the honest unit
    for a whole directory that is developed elsewhere: `test/wasm/` was 37
    identical rows saying one thing, which is how a real census becomes
    unreadable and a gate becomes permanently red.

    Same three-way shape as tools/fpc_diff_probe.sh's DIFF / [known] /
    [by design]: tagging a temporary state as permanent is a lie with a cost,
    and so is the reverse.
    """
    out, bad, parked = {}, [], {}
    if not os.path.exists(EXEMPT):
        return out, bad, parked
    with open(EXEMPT) as f:
        for n, line in enumerate(f, 1):
            line = line.split("#", 1)[0].strip()
            if not line:
                continue
            parts = line.split(None, 1)
            if len(parts) < 2 or not parts[1].strip():
                bad.append((n, parts[0] if parts else line))
                continue
            path, reason = parts[0], parts[1].strip()
            if reason.startswith("parked:"):
                rest = reason[len("parked:"):].split(None, 1)
                if len(rest) < 2 or not rest[1].strip():
                    bad.append((n, path))
                    continue
                parked[path] = (rest[0], rest[1].strip())
            else:
                out[path] = reason
    return out, bad, parked


def _covered(path, entries):
    """True when `path` is named by an entry, directly or under a `dir/` one."""
    if path in entries:
        return path
    for e in entries:
        if e.endswith("/") and path.startswith(e):
            return e
    return None


def wired_paths(prov=None, dir_refs=None):
    """Every test/ path mentioned by the Makefile or by a tools/ script.

    One pass over each file, collecting `test/...` tokens. Deliberately textual:
    the question is whether anything REFERENCES the file, and a reference is
    textual regardless of which variable expands around it.

    `dir_refs`, if given, is filled with the tokens that genuinely name a
    DIRECTORY whose whole contents are reached -- see the classifier below.
    consumed_by() uses that set instead of re-deriving one from the token text,
    which is what let a truncated path blanket a directory it never ran.
    """
    seen = set()
    var_dirs = set()
    pat = re.compile(r"test/[A-Za-z0-9_./+-]+")
    # A COMMENT IS NOT WIRING. The scan below is textual on purpose (a
    # reference is a reference regardless of which variable expands around
    # it), but it read a mention inside a comment as a build rule, and the
    # failure direction is the bad one: a commented-out mention makes an
    # orphan look WIRED, so the checker reports nothing and the gap it exists
    # to surface stays invisible. Measured on csqlite_file_probe.c, whose only
    # two mentions in the tree are "same shape as csqlite_file_probe.c" in a
    # Makefile comment and the same sentence in a C comment -- enough to mark
    # it wired, and then to report its (correct) exemption as STALE, which is
    # the same defect twice: once hiding a gap, once inviting someone to
    # delete the exemption that was covering it.
    #
    # APERTURE: full-line comments only -- a line whose first non-blank
    # character is `#`, which covers Makefile comments, `#`-led shell and
    # Python lines, and a `#` comment inside a recipe body. A TRAILING comment
    # is deliberately NOT stripped: `#` is legal inside a recipe's shell
    # quoting, so cutting at one would drop real references, and dropping a
    # real reference is the worse direction here. Prose inside a Python
    # docstring is likewise still counted as a reference.
    #
    # A TOOL MUST NOT BE ITS OWN WITNESS. This file is in tools/ and scans
    # tools/, so its own SKIP_DIRS literal -- `("test/pascal-conformance/",
    # "test/c-conformance/", ...)` -- was collected as a reference and credited
    # those directories. Nothing was lost, because SKIP_DIRS excludes them from
    # the subject list anyway, so the credit was granted to files that were
    # never going to be reported. But the check was reading its own
    # documentation as evidence, and the next path someone writes into a
    # literal here would silently widen the blanket with no rule behind it.
    files = [os.path.join(ROOT, "Makefile")]
    tools = os.path.join(ROOT, "tools")
    for fn in sorted(os.listdir(tools)):
        if fn.endswith((".sh", ".py")) and fn not in _SELF_DOCS:
            files.append(os.path.join(tools, fn))
    for path in files:
        try:
            with open(path, errors="replace") as f:
                text = f.read()
        except OSError:
            continue
        for n, line in enumerate(text.splitlines(), 1):
            if line.lstrip().startswith("#"):
                continue
            for m in pat.finditer(line):
                tok = m.group(0)
                seen.add(tok)
                if prov is not None:
                    prov.setdefault(tok, []).append(
                        (os.path.relpath(path, ROOT), n))
                if dir_refs is not None:
                    d = classify_dir_ref(tok, line, m.end())
                    if d:
                        dir_refs.add(d)
                    elif tok.endswith("/") and os.path.isdir(
                            os.path.join(ROOT, tok.rstrip("/"))):
                        var_dirs.add((tok.rstrip("/"), path))
    # A path built around a variable -- `$ROOT/test/gui/$name.pas` -- does not
    # blanket its directory (that is the bug this classifier exists to stop),
    # but it is not nothing either: the script that writes it supplies `$name`
    # somewhere, and in every instance in this tree it does so as a bare word
    # (`run_gui_test test_pcl_click`). So credit exactly the files in that
    # directory whose STEM the same file names, and no others. That is what
    # separates the ten test_pcl_* cases gui_suite.sh really runs from the five
    # beside them that it does not -- a distinction the blanket erased in the
    # direction that hides work.
    for d, path in sorted(var_dirs):
        try:
            with open(path, errors="replace") as f:
                text = "\n".join(l for l in f.read().splitlines()
                                 if not l.lstrip().startswith("#"))
        except OSError:
            continue
        for rel in git_ls(d):
            # DIRECT children only. `test/gui/$name.pas` can name a file in
            # test/gui; it cannot reach one in a subdirectory, because the
            # token ends at the variable and `.pas` follows it. Without this,
            # tools/check_test_wiring_devtest.py -- which carries `test/gui/`
            # inside a FIXTURE string and defines its own `def main()` --
            # credited test/gui/helloworld/main.pas on the strength of that
            # `main`. Measured, and it is the same shape as everything else in
            # this file: a mention that describes the check was read as
            # evidence about the tree.
            if os.path.dirname(rel) != d:
                continue
            stem = os.path.splitext(os.path.basename(rel))[0]
            # The lookbehind excludes `/` on purpose: gui_suite.sh names
            # `$ROOT/apps/ide/eliah/main.pas`, and without it that credited
            # test/gui/helloworld/main.pas -- a DIFFERENT file with the same
            # stem, reached through a path component. A bare word is the
            # evidence; a path component naming something else is not.
            if re.search(r"(?<![\w./-])%s(?![\w-])" % re.escape(stem), text):
                seen.add(rel)
                if prov is not None:
                    prov.setdefault(rel, []).append(
                        (os.path.relpath(path, ROOT), 0))
    return seen


def git_ls(d):
    """Tracked paths under a directory, relative to ROOT."""
    out = subprocess.run(["git", "ls-files", d], cwd=ROOT,
                         capture_output=True, text=True)
    return [l for l in out.stdout.splitlines() if l.strip()]


def classify_dir_ref(tok, line, end):
    """Is this token a reference that reaches a whole DIRECTORY's contents?

    `-Futest/case_units` names a directory and never the unit inside it, so
    crediting every file under it is right. The old rule inferred that from the
    token alone -- a `/` and no extension -- and a truncated path satisfies it
    just as well as a real one, because the collector's pattern excludes `$`:

        tools/gui_suite.sh:28   local src="$ROOT/test/gui/$name.pas"

    yields the token `test/gui/`, which rstrips to a directory with no
    extension and blanketed all 26 files under test/gui. The line that caused
    it is the line proving only SOME of them run: five files there were run by
    nothing while the report read zero. The failure is one-directional -- it can
    only ever remove entries from the report, never add one -- which is what
    makes it a false all-clear rather than noise, and a green that is wrong
    waits years where a red is triaged within the hour.

    So the trailing `/` is the tell, and it separates the two cases exactly:

      * `test/fgl`, `test/case_units`, `test/nilpy_units/pkgcorpus` -- the token
        ENDS at the directory name because the text did. A real reference.
      * `test/gui/` -- the token ends at a `/` because the pattern hit something
        it cannot match, i.e. a variable. Truncated; it names a file we cannot
        see, not the directory.

    The one truncation that IS a directory reference is a glob over its
    contents (`for p in test/lua/*.lua`), which does run them all, so a `*`
    immediately after the token keeps the credit.

    Finally the token must actually BE a directory. `test/test_asm_emit_$$t.pas`
    truncates to `test/test_asm_emit_`, which has a `/` and no extension and is
    not a directory at all.
    """
    d = tok.rstrip("/")
    if "/" not in d or os.path.splitext(d)[1]:
        return None
    if d == "test":                      # names everything; never a reference
        return None
    if tok.endswith("/") and line[end:end + 1] != "*":
        return None                      # truncated at a variable, not a dir
    if not os.path.isdir(os.path.join(ROOT, d)):
        return None
    return d


def consumed_by(wired, subject_paths, dir_refs=None):
    """Paths reached INDIRECTLY from something already wired.

    A bare "is this path in the Makefile" test has two large false-positive
    classes, and both are real wiring rather than gaps:

      * a helper compiled through a DIRECTORY reference -- `-Futest/case_units`
        names the dir, never `uPSUtils.pas`;
      * a unit or header pulled in by a wired test's own `uses` / `#include`
        -- `cenum_lib.c` is exercised by the test that includes it.

    Both are "something runs it", which is the question. Reporting them would
    train people to ignore the check, which costs more than the gaps it finds.
    """
    reached = set()
    # 1. directory references, as classified by classify_dir_ref() -- NOT
    #    re-derived from the token text here. Deriving them from "has a slash
    #    and no extension" is what let `test/gui/`, truncated at a shell
    #    variable, blanket 26 files of which five were run by nothing.
    dirs = set(dir_refs or ())
    for p in subject_paths:
        d = os.path.dirname(p)
        while d and d != "test":
            if d in dirs:
                reached.add(p)
                break
            d = os.path.dirname(d)
    # 2. imports from a wired subject: uses <name> / #include "<name>"
    stem = {}
    for p in subject_paths:
        stem.setdefault(os.path.splitext(os.path.basename(p))[0].lower(), []).append(p)
    # Not only at the start of a line: `program qg; {$mode objfpc} uses a, b;`
    # is one line. Comments are removed first (_strip_pascal_comments), so a
    # sentence in a comment that says "uses x;" credits nothing.
    uses_re = re.compile(r"(?:^|;|\binterface\b|\bimplementation\b)"
                         r"\s*uses\s+([^;]+);", re.I | re.M)
    # …and the two halves of one uses ENTRY: see the split loop below.
    # `in`/`as` are dropped by the identifier pass matching them as names that
    # simply correspond to no test file, which is the same way the NilPy import
    # pass already tolerates stdlib module names.
    inc_re = re.compile(r'#\s*include\s+"([^"]+)"')
    # NilPy imports a sibling .npy as a MODULE, so the reference is a bare
    # identifier with no path and no extension -- nothing the other two patterns
    # can see. Missed on the first cut, and it surfaced exactly as predicted: a
    # legitimate helper (test_nilpy_file_dunder_helper.npy, imported by
    # test_nilpy_file_dunder.npy) sitting in the report, which is how a list
    # becomes something people skim.
    # `import x.pas as w` and `import 'x.pas' as w` name a FILE: see below.
    py_re = re.compile(r"^\s*(?:import\s+([\w.]+|'[^'\n]+'|\"[^\"\n]+\")"
                       r"|from\s+([\w.]+)\s+import)", re.M)
    # Follow imports until nothing new turns up: a unit used by a unit of a
    # wired test is compiled by that test too. Each file is read once.
    todo = [p for p in subject_paths if p in wired or p in reached]
    queued = set(todo)
    while todo:
        p = todo.pop()
        try:
            with open(os.path.join(ROOT, p), errors="replace") as f:
                text = f.read()
        except OSError:
            continue
        if p.lower().endswith(_PASCAL_EXTS):
            text = _strip_pascal_comments(text)
        names = []
        for m in uses_re.findall(text):
            for n in m.split(","):
                n = n.strip().lower()
                # A uses ENTRY is not always a bare name. Three spellings put a
                # file where a name goes, and splitting on commas alone leaves
                # the whole entry as one unmatchable string:
                #     uses mymod in 'mymod.pas'      the Delphi/FPC form
                #     uses './mymod.pas' as m        pxx's quoted-path + alias
                #     uses './lib2.c' as c           …the cross-language one
                # Take BOTH halves of each entry -- every bare identifier and
                # the basename of every quoted path -- because either can be
                # the thing that names a helper. Measured: three helpers of
                # test_uses_in_explicit_file.pas sat in the unwired report the
                # day `in` landed, and they are reached from a wired test.
                names += [q.rsplit("/", 1)[-1].rsplit(".", 1)[0]
                          for q in _quoted_re.findall(n)]
                names += _ident_re.findall(_quoted_re.sub(" ", n))
        names += [os.path.splitext(os.path.basename(i))[0].lower()
                  for i in inc_re.findall(text)]
        for a, b in py_re.findall(text):
            # last dotted component; stdlib names simply match no test file
            mod = (a or b).strip("'\"").rsplit("/", 1)[-1].lower()
            base, ext = os.path.splitext(mod)
            names.append(base if ext in _IMPORT_EXTS else mod.split(".")[-1])
        for n in names:
            for q in stem.get(n, ()):
                reached.add(q)
                if q not in queued:
                    queued.add(q)
                    todo.append(q)
    return reached


_PASCAL_EXTS = (".pas", ".pp", ".inc", ".lpr", ".dpr")
_IMPORT_EXTS = (".pas", ".pp", ".npy", ".py", ".c", ".h")
_pas_token_re = re.compile(r"'[^'\n]*'|\{[^}]*\}|\(\*.*?\*\)|//[^\n]*", re.S)


def _strip_pascal_comments(text):
    """Pascal source with each comment replaced by a space; strings stay."""
    return _pas_token_re.sub(
        lambda m: m.group(0) if m.group(0)[0] == "'" else " ", text)


_quoted_re = re.compile(r"'([^']*)'")
_ident_re = re.compile(r"[a-z_][a-z_0-9.]*")


# Files that could INVOKE a runner. Deliberately not "every tracked file", and
# the difference is the whole check: at fa4d9c43f^, `check_nilpy_objlocal.sh`
# was named by four files and run by none of them -- LOGBOOK.md and two tickets
# (history), `objlocal_slice.npy:9` (*"N_ITERS is substituted by
# check_nilpy_objlocal.sh"*) and `wasmhost.js:66` (*"could not instantiate its
# own fixture"*). The last two are the interesting pair: they are files the
# script USES, pointing back at it, so a corpus of "anything that mentions the
# name" reads a runner's own dependencies as its callers and can never report
# an orphan that has any fixture at all.
#
# .js is out on that evidence and not on principle -- if a .js host ever
# genuinely spawns a check, this list is where that gets fixed, and the fix is
# a measurement, not an argument.
_INVOKER_EXT = (".sh", ".py", ".mk")


def runner_paths():
    """git-tracked *.sh under test/, minus SKIP_DIRS. Tracked-only, as subjects()."""
    out = subprocess.run(["git", "ls-files", "test/"], cwd=ROOT,
                         capture_output=True, text=True).stdout.split()
    return sorted(p for p in out
                  if p.endswith(".sh")
                  and not any(p.startswith(d) for d in SKIP_DIRS))


def unreferenced_runners(runners):
    """Runners no other invokable file names at all. -> {path: None}.

    THE QUESTION IS LOCAL ON PURPOSE, and the alternative was measured before
    this was written. Asked GLOBALLY -- "is this reachable from the Makefile or
    a tools/ script" -- the answer today is 47 of 48, because test/wasm/ is run
    by hand and check_all.sh is itself named by no rule. That is true, already
    known, recorded as an absence with a named cause, and printing it here every
    run would be a check that flags everything, which is as empty as one that
    never fires. So a sibling runner counts as an invoker: this census asks
    whether a suite can SEE its own members, not whether a tier runs the suite.
    Coverage of the suite by a tier is a different claim with a different owner.

    A runner that nothing names cannot be reached by any route, whatever the
    suite's tier status -- which is why the local question still catches the
    case that motivated it and the global one adds nothing on top.
    """
    named = {r: False for r in runners}
    # Tracked AND untracked-not-ignored, for the same reason added_since() reads
    # the working tree: the per-push arm asks its question at the moment the new
    # runner and the edit that wires it are both still uncommitted, and a corpus
    # of only tracked files would answer about a repo that does not exist yet.
    corpus = subprocess.run(["git", "ls-files"], cwd=ROOT,
                            capture_output=True, text=True).stdout.split()
    corpus += subprocess.run(["git", "ls-files", "--others",
                              "--exclude-standard"], cwd=ROOT,
                             capture_output=True, text=True).stdout.split()
    bases = {os.path.basename(r): r for r in runners}
    for f in corpus:
        if not f.endswith(_INVOKER_EXT) \
           and not os.path.basename(f).startswith("Makefile"):
            continue
        # THIS FILE IS NOT AN INVOKER, and leaving it in the corpus made the
        # check clear a file by DOCUMENTING it. Measured while writing this:
        # the comment below the census named test/manual/try_synapse_compile.sh
        # as the example of a legitimate hand-run script, check_test_wiring.py
        # is a .py, and the scan read its own prose as a reference -- so the one
        # true positive in the tree went to zero and the checker printed OK.
        #
        # wired_paths() has carried this exact exclusion, with a comment saying
        # *"the check was reading its own documentation as evidence"*, since
        # before this census existed. The fix was already in the file, roughly a
        # hundred lines up, and writing a second scan reproduced the bug the
        # first scan was patched for. A warning is only a guard on the line
        # someone is reading; it is not one on the line they are typing.
        if os.path.basename(f) in _SELF_DOCS:
            continue
        try:
            with open(os.path.join(ROOT, f), encoding="utf-8",
                      errors="replace") as fh:
                text = fh.read()
        except OSError:
            continue
        for b, r in bases.items():
            if r == f:
                continue          # a script naming itself proves nothing
            if b in text or r in text:
                named[r] = True
    return {r: None for r in runners if not named[r]}


def subjects():
    """Test subjects, git-tracked only.

    Tracked-only on purpose: an untracked file in test/ is somebody's scratch,
    and failing a shared check on it would make the check something people
    learn to bypass.
    """
    out = subprocess.run(["git", "ls-files", "test/"], cwd=ROOT,
                         capture_output=True, text=True).stdout.split()
    keep = []
    for p in out:
        if not p.endswith(SUBJECT_EXT):
            continue
        if any(p.startswith(d) for d in SKIP_DIRS):
            continue
        keep.append(p)
    return sorted(keep)


def _git_lines(args):
    """Run a git query under ROOT. -> list of lines, or None if it could not run.

    None propagates the third state up; see added_since."""
    try:
        out = subprocess.run(["git", "-C", ROOT] + args,
                             capture_output=True, text=True)
    except OSError:
        return None
    if out.returncode != 0:
        return None
    return [ln.strip() for ln in out.stdout.splitlines() if ln.strip()]


def added_since(rev):
    """Test subjects this push ADDED, per git. -> set, or None if git cannot say.

    None is a THIRD state and the caller must not collapse it into "nothing
    added": a query that could not run and a query that found nothing are the
    same empty set, and treating them alike is how a check reports success by
    not running (`--since` on a fresh clone with no origin ref, for one).

    THREE SOURCES, AND THE LAST TWO ARE THE POINT. The committed range alone
    made this arm UNFAILABLE for anyone following the prescribed workflow.
    CLAUDE.md says gate BEFORE you commit -- it has to, because gate.sh's FPC
    seed canary only runs while `compiler/**` is dirty -- and at that moment a
    brand-new test file is untracked, in no commit, and `rev..HEAD` is empty.
    So `gate.sh quick` printed `PASS this push wires the tests it adds` over
    zero rows, every time, for everybody doing it right. Found 2026-09-04 by
    frankH after four method-pointer tests landed unwired through a green gate
    and reddened `tools-devtest#00` in the tier instead; the same four are why
    `bug-t-...` was not needed and this was.

    A guard that cannot fail is not a guard, and this one printed PASS. The
    working tree is where the answer lives at the moment the question is asked.
    """
    committed = _git_lines(["log", "--diff-filter=A", "--format=",
                            "--name-only", "%s..HEAD" % rev, "--", "test"])
    if committed is None:
        return None
    # Staged adds: `git add`ed but not yet committed -- the state a gate run
    # between `add` and `commit` sees.
    staged = _git_lines(["diff", "--cached", "--diff-filter=A",
                         "--name-only", "--", "test"])
    if staged is None:
        return None
    # Untracked: written and not yet added -- the state the PRESCRIBED order
    # sees, and the one that made this unfailable.
    untracked = _git_lines(["ls-files", "--others", "--exclude-standard",
                            "--", "test"])
    if untracked is None:
        return None
    return set(committed) | set(staged) | set(untracked)


def elf_adds(paths, exempt):
    """Files this push adds under test/ whose first four bytes are \\177ELF.

    A compiled executable is never a test source and never a fixture, so this is
    a magic-number read over a list added_since() has already built -- which is
    the whole reason the check lives here rather than in gate.sh: gate.sh is
    read INCREMENTALLY by /bin/sh, so editing it corrupts a run in flight, while
    a Python tool is loaded whole.

    WHY A PATTERN CANNOT DO THIS JOB. .gitignore already carries `test/test_*`
    and `test/tmp_*` and they are correct. Three ELF probes still reached origin
    from three different seats in ten days -- test/tgf, test/tfr_fpc, test/trf --
    because an ad-hoc probe name matches neither, and the names are arbitrary BY
    DEFINITION. Adding one to the ignore list fixes exactly one member of an
    unbounded set. What is not arbitrary is the first four bytes.

    AND THE MITIGATION EVERYONE REACHES FOR DOES NOT WORK. "Build probes outside
    the repo" is the advice the filing carried, and it fails for the commonest
    reason anyone runs fpc here: `fpc -oNAME /path/in/repo/test/x.pas` writes
    NAME NEXT TO THE SOURCE, not into the current directory. Measured
    2026-09-06 -- source in one directory, cwd in another, the binary landed
    beside the source and the cwd stayed empty. So a session diffing a repo
    fixture against fpc from its own scratchpad still drops an executable into
    test/, which is a fourth instance the day the first three were cleaned up.
    Being outside the repo is not enough; the OUTPUT PATH has to be spelled.

    Honours test/UNWIRED.txt, since that is the documented escape hatch, but
    an exemption there says "nothing runs this file" -- a different claim from
    "this executable belongs in the repo" -- so a reason that only says the
    former is not really an answer here.
    """
    bad = []
    for q in sorted(paths):
        if _covered(q, exempt):
            continue
        try:
            with open(os.path.join(ROOT, q), "rb") as fh:
                if fh.read(4) == b"\x7fELF":
                    bad.append(q)
        except OSError:
            # Enumerated by git and not on disk: added then deleted or renamed
            # in the working tree. Not this check's business, and NOT a reason
            # to fail -- a guard that fires on a file nobody has teaches people
            # to bypass it.
            continue
    return bad


def main(argv=None):
    # --since <rev>: ask the PER-PUSH question instead of the census one.
    #
    # The census ("what is unwired in this tree?") is expensive to act on -- 47
    # files today, most in deferred lanes -- so it lives in limited+full where a
    # sweep can work it. But it answers slowly and addresses nobody: frankwasm
    # wrote nine tests on 2026-08-30, this checker named all nine and exited 1
    # all day, and one of them was a campaign's acceptance test that had been
    # run by nothing but its author's hand.
    #
    # "Did THIS push add a test nothing runs?" is the cheap half, and it lands
    # on someone who can act now -- the agent who just wrote the file still
    # knows what it should assert and has the oracle in their head, which is
    # exactly what a sweep three weeks later must reconstruct.
    #
    # The census is not replaced and must not be: draining 47 does nothing
    # about the ~8/day being created. Counted 2026-08-30: 45 at frankwasm's
    # measurement, 47 hours later, which is the drift its own batch-1 note
    # called in 2026-08-19 -- "the orphan population grows faster than it
    # drains, so twenty-one was a snapshot and never a census."
    since = None
    argv = sys.argv[1:] if argv is None else list(argv)
    if argv and argv[0] == "--since":
        if len(argv) < 2:
            print("check-test-wiring: --since needs a revision")
            return 2
        since = argv[1]
    elif argv:
        print("check-test-wiring: unknown argument %r (only --since <rev>)"
              % argv[0])
        return 2

    exempt, bad, parked = read_exemptions()
    if bad:
        print("check-test-wiring: %s has %d entr(y/ies) with no REASON:"
              % (os.path.relpath(EXEMPT, ROOT), len(bad)))
        for n, p in bad:
            print("  line %d: %s" % (n, p))
        print("  An exemption without a reason is the invisible-work problem "
              "this check exists to remove. Give each one a reason.")
        return 1

    prov = {}
    dir_refs = set()
    wired = wired_paths(prov, dir_refs)
    subs = subjects()

    # IN --since MODE THE WORKING TREE IS PART OF THE POPULATION, and without
    # it this arm cannot fail for anyone following the prescribed workflow.
    # subjects() is git-tracked-only on purpose (see its docstring: an
    # untracked file in test/ is somebody's scratch, and failing a shared
    # census on scratch teaches people to bypass the check). That reasoning is
    # right for the CENSUS and it silently disarmed the per-push arm, because
    # the two questions were sharing one enumeration.
    #
    # The window, stated exactly: a file added in a commit is inside
    # `origin/master..HEAD` only between `git commit` and `git push` -- and
    # CLAUDE.md says GATE BEFORE YOU COMMIT, which it must, because gate.sh's
    # FPC seed canary only runs while `compiler/**` is dirty. So the one moment
    # the arm could see the file is the one moment nobody runs it, and after
    # the push the range never contains it again. A PERMANENT miss, printing
    # `PASS this push wires the tests it adds` over zero rows.
    #
    # Found 2026-09-04 by frankH, after four method-pointer tests went in
    # through a green gate and reddened tools-devtest#00 in the tier instead.
    # The census stays tracked-only and unchanged; only --since widens, and the
    # documented out for a file that is genuinely not a test is test/UNWIRED.txt
    # with a reason -- scratch belongs in the session scratchpad, not in test/.
    added = None
    if since is not None:
        added = added_since(since)
        if added is None:
            # The third state, said out loud. Never 0 with a success line:
            # that is the shape this whole checker exists to refuse.
            print("check-test-wiring: CANNOT SCOPE — `git log %s..HEAD` failed "
                  "(no such rev?). Nothing was checked; this is not a pass."
                  % since)
            return 2
        extra = sorted(q for q in added
                       if q.endswith(SUBJECT_EXT)
                       and not any(q.startswith(d) for d in SKIP_DIRS)
                       and q not in subs
                       and os.path.exists(os.path.join(ROOT, q)))
        # BEFORE the extension filter above narrows to test sources, ask the
        # other question of the same list: is any of this a compiled binary?
        # `extra` keeps only SUBJECT_EXT paths, so a probe called `trf` -- no
        # extension, which is what an ad-hoc name looks like -- is dropped one
        # line up and would never be seen again.
        elfs = elf_adds(added, exempt)
        if elfs:
            print("check-test-wiring: %d COMPILED BINARY(S) added under test/:"
                  % len(elfs))
            for q in elfs:
                print("  %s" % q)
            print("  These are \\177ELF executables. A compiled binary is never a "
                  "test source and never a fixture, and three reached origin "
                  "from three seats in ten days because .gitignore can only "
                  "match names and ad-hoc probe names are arbitrary.")
            print("  Delete it, and spell the OUTPUT PATH when you build a "
                  "probe: `fpc -o<name> <repo>/test/x.pas` writes <name> NEXT "
                  "TO THE SOURCE, not into your current directory, so running "
                  "fpc from a scratchpad does not save you. Give -o an "
                  "absolute path into the scratchpad instead.")
            print("  bug-t-nothing-stops-a-probe-binary-being-committed-under-test")
            return 1
        subs = sorted(set(subs) | set(extra))

    reached = consumed_by(wired, subs, dir_refs)

    # THE RUNNER CENSUS. Everything above is about SUBJECTS; this is about the
    # scripts that run them, and the two cannot share an enumeration because a
    # runner is not a subject -- see the module docstring for the case that
    # motivated it.
    runners = runner_paths()
    if since is not None and added:
        runners = sorted(set(runners) | {
            q for q in added
            if q.endswith(".sh")
            and not any(q.startswith(d) for d in SKIP_DIRS)
            and os.path.exists(os.path.join(ROOT, q))})
    # EXACT ENTRIES ONLY, and this is the correction that made the check able
    # to catch its own motivating case. A `dir/` entry answers the SUBJECT
    # question -- "nothing on master wires this tree, and nothing should until
    # the branch lands" -- which is a claim about the directory's relationship
    # to the build. Whether a directory's own entry point can see its own
    # members is a DIFFERENT claim, and a parked tree still has one: test/wasm/
    # is parked and `check_all.sh` names 43 of its 44 siblings, so the internal
    # question is not merely live there, it is the only one that is.
    #
    # Wired through _covered() first, and the park swallowed exactly the file
    # this census was built for: check_nilpy_objlocal.sh sits under test/wasm/,
    # parked since 2026-08-30, months before it was written. The check would
    # have printed OK over it. An exemption for one question silently answering
    # another is the same animal as every instrument in the playbook -- correct
    # about something else.
    #
    # An exact-path entry still exempts, because that is a person naming THIS
    # runner and saying why (test/manual/try_synapse_compile.sh: needs a
    # checkout the repo does not vendor).
    orphan_runners = [r for r in unreferenced_runners(runners)
                      if r not in exempt and r not in parked]
    # A PARK WHOSE TICKET HAS CLOSED IS NOT A PARK, and this is the whole
    # reason parks are a separate kind. An exemption is forever by design; a
    # park borrows a live ticket's authority, so when that ticket closes the
    # authority is gone and the files must come back into the census. Refused
    # loudly rather than quietly downgraded -- a park that decays into an
    # exemption is exactly the silent widening this checker exists to stop.
    expired = []
    for path, (slug, _reason) in sorted(parked.items()):
        st = _ticket_state(slug)
        if st != "open":
            expired.append((path, slug, st))
    if expired:
        print("check-test-wiring: %d PARK(S) whose ticket is no longer open:"
              % len(expired))
        for path, slug, st in expired:
            print("  %-38s parked:%s is %s" % (path, slug, st))
        print("  A park borrows a live ticket's authority to say 'not yet'. "
              "When the ticket closes, so does the park — wire the files, or "
              "convert the line to a real exemption with a reason that stands "
              "on its own. Do not repoint it at another open ticket to quiet "
              "this.")
        return 1

    unwired = [p for p in subs
               if p not in wired and p not in reached
               and not _covered(p, exempt) and not _covered(p, parked)]
    parked_hits = {}
    for p in subs:
        if p in wired or p in reached or _covered(p, exempt):
            continue
        e = _covered(p, parked)
        if e:
            parked_hits.setdefault(e, []).append(p)

    # An exemption for a file that IS wired (or no longer exists) is stale, and
    # a stale exemption silently widens the check's blind spot over time.
    #
    # BUT A STALE REPORT INVITES A DELETION, and deleting a CORRECT exemption
    # re-opens the very gap it was covering -- so the claim needs evidence
    # proportional to what acting on it costs. Two strengths, because they are
    # not equally sure:
    #
    #   hard      the file is gone, or the Makefile names it in a live line.
    #             Acting on this is safe.
    #   advisory  the only reference is a tools/ script NAMING the path. That
    #             is not proof anything RUNS it: a devtest that lists test
    #             files as DATA mentions them exactly like a runner that
    #             executes them. Measured -- csqlite_file_probe.c was reported
    #             stale on the strength of a `("test/csqlite_file_probe.c",
    #             "/tmp/...")` tuple in testmgr_hardcoded_tmp_devtest.py, which
    #             asserts about the file's CONTENT and never builds it. Its
    #             exemption is correct and deleting it would have been a real
    #             loss.
    #
    # Deliberately not resolved by a heuristic ("does this script look like it
    # runs the file"): that is a signature list wearing a different hat, it
    # goes stale silently, and the honest move is to hand the reader the
    # citation and let them judge.
    def _mk_backed(path):
        return any(f == "Makefile" for f, _ in prov.get(path, []))

    gone = [p for p in exempt
            if not p.endswith("/")
            and not os.path.exists(os.path.join(ROOT, p))]
    stale = [p for p in exempt if p in wired and _mk_backed(p)] + gone
    advisory = [p for p in exempt
                if p in wired and p not in stale and not _mk_backed(p)]

    # THE POPULATION IS PRINTED ON EVERY PATH, not only the silent one.
    # It used to be part of the all-clear line, so the one number that says
    # whether this check LOOKED AT ANYTHING appeared precisely when there was
    # nothing else to say -- and vanished the moment the output was non-trivial
    # (today: one advisory, so no count at all). A scanner that reports "no
    # findings" without the size of the population it searched cannot be
    # distinguished from a scanner whose scan stopped matching, and the two
    # read identically. Measured 2026-08-30: `tools/test_wiring_gate_devtest.py`
    # passed against a tree containing ZERO test files.
    if since is not None:
        scoped = sorted(p for p in unwired if p in added)
        print("check-test-wiring: %d test file(s) added since %s (committed, "
              "staged or untracked), %d of them wired into nothing"
              % (len(added), since, len(scoped)))
        new_orphans = sorted(r for r in orphan_runners if r in added)
        if new_orphans:
            print("check-test-wiring: THIS PUSH ADDS %d RUNNER(S) THAT NOTHING "
                  "NAMES:" % len(new_orphans))
            for r in new_orphans:
                print("  %s" % r)
            print("  No Makefile, script or sibling check mentions the file at "
                  "all, so no route reaches it. Add it to its directory's "
                  "entry point (test/wasm/check_all.sh runs its siblings in a "
                  "loop), or to %s WITH A REASON if it is meant to be run by "
                  "hand." % os.path.relpath(EXEMPT, ROOT))
        if not scoped:
            return 1 if new_orphans else 0
        print("check-test-wiring: THIS PUSH ADDS %d TEST FILE(S) THAT NOTHING "
              "RUNS:" % len(scoped))
        for p in scoped:
            print("  %s" % p)
        print("  A file in test/ is not a test until a rule runs it. Wire each")
        print("  into a Makefile rule — or, if it is a helper/fixture or is")
        print("  deliberately staged, add it to %s WITH A REASON."
              % os.path.relpath(EXEMPT, ROOT))
        print("  (Do not delete the test to clear this. That is the one")
        print("   response that loses the work you just did.)")
        return 1

    print("check-test-wiring: scanned %d test subject(s) and %d runner(s) "
          "against %s"
          % (len(subs), len(runners), os.path.relpath(EXEMPT, ROOT)))

    # PARKS ARE PRINTED, ALWAYS, AND WITH THEIR COUNT. A park is not a pass and
    # must not read like one: the whole risk of the category is that a number
    # moved out of the census and nobody sees it again. Naming the ticket on the
    # line is what makes the park re-checkable by a reader as well as by the
    # expiry rule above.
    if parked_hits:
        n = sum(len(v) for v in parked_hits.values())
        print("check-test-wiring: %d file(s) PARKED against a live ticket — "
              "not wired here, and that is tracked, not forgotten:" % n)
        for e in sorted(parked_hits):
            slug, reason = parked[e]
            print("  %-22s %4d file(s)  [%s]" % (e, len(parked_hits[e]), slug))
            print("      %s" % reason)

    if not unwired and not stale and not advisory and not orphan_runners:
        print("check-test-wiring: OK — all referenced by a rule or explained")
        return 0

    if unwired:
        print("check-test-wiring: %d test file(s) NOT referenced by any build "
              "rule or tools/ script — they exist, and nothing runs them:"
              % len(unwired))
        for p in unwired:
            print("  %s" % p)
        print("  Wire each into a rule, or add it to %s with a reason."
              % os.path.relpath(EXEMPT, ROOT))
    if orphan_runners:
        print("check-test-wiring: %d runner script(s) NAMED BY NOTHING — not "
              "by the Makefile, not by a tools/ script, not by a sibling "
              "check:" % len(orphan_runners))
        for r in orphan_runners:
            print("  %s" % r)
        print("  A runner nothing names cannot be reached by any route. Add it "
              "to its directory's entry point, or to %s with a reason."
              % os.path.relpath(EXEMPT, ROOT))
    if stale:
        print("check-test-wiring: %d STALE exemption(s) — wired or gone, so the "
              "entry now only hides future gaps:" % len(stale))
        for p in stale:
            print("  %s" % p)
    if advisory:
        print("check-test-wiring: %d exemption(s) whose only reference is a "
              "tools/ script NAMING the path — a mention is not proof anything "
              "runs it, so verify before deleting:" % len(advisory))
        for p in advisory:
            where = ", ".join("%s:%d" % fl for fl in prov.get(p, [])[:3])
            print("  %-46s named by %s" % (p, where))
    return 1 if (unwired or stale or orphan_runners) else 0


if __name__ == "__main__":
    sys.exit(main())
