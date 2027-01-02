#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""Devtest: no NEW hardcoded /tmp path in a compiled test source.

A Makefile sweep can only reach paths the RECIPE names, and testmgr privatizes
the recipe text it executes — not string constants inside a binary it runs. So a
`/tmp` path written at RUNTIME by a compiled test is invisible to both, and two
concurrent runs share it even under testmgr, the one runner everyone assumes is
isolated (chore-t-test-binaries-hardcode-unsweepable-tmp-paths).

This is a RATCHET, not a repair. The 61 existing pairs are listed in KNOWN and
the guard is green on them; anything NOT listed fails. Track T owns the shape and
this guard; the individual sources belong to their lanes — the `.c` fixtures to
C, the `.npy` ones to N, `lib_*`/`examples` to B — so the fixes are theirs to
make and each removal here is one line.

Measured while writing this, and it is the argument for a ratchet: the ticket
recorded 37 files at its landing commit, and there are 40 now. `/tmp/x` went away
and `/tmp/b` arrived (test_nilpy_oserror_class_and_message.npy). The class grows
on its own.

TWO CORRECTIONS to that ticket's counts, both from scanning STRING LITERALS
rather than raw text:

  * `/tmp/httpdemo` in examples/net/httpdemo.pas is in a COMMENT showing the
    build command, not a runtime path;
  * likewise `/tmp/x` in test/csqlite_thread_test.c and
    test/csqlite_parity_selfcompiled.c — the ticket calls these the most likely
    name in the repo to be clobbered from outside, and at runtime neither test
    opens it at all.

A path a binary never writes is not a collision, so the residue is smaller than
the ticket says.

LOAD-BEARING, do not "fix" these by sweeping them into $TESTTMP — the path is
what the test ASSERTS about:

  * test/lib_platform_esp.pas — `/tmp/no-host-fallback*` exist to prove the ESP
    PAL REFUSES them. A different path still proves it; a rewritten one that
    silently succeeds does not.
  * test/crtl_stat_errno_enoent_b235.c — `/tmp/pxx_b235_no_such_dir_zzz/nope.file`
    depends on NOT existing. Relocating it under a fresh scratch dir is fine;
    creating it is not.

Run: python3 tools/testmgr_hardcoded_tmp_devtest.py
"""
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
PAT = re.compile(r'["\']((?:/tmp/[^"\']*))["\']')
EXTS = {".c", ".pas", ".npy", ".lua", ".h", ".inc", ".py"}
ROOTS = ("test", "lib", "examples")

# Fine as they are, with the reason.
ALLOWED_FILES = {
    "lib/rtl/sysutils.pas":
        "RTL implementation, not a test — it names /tmp as the default temp "
        "directory, which is the thing under test rather than a scratch file",
    "lib/crtl/include/paths.h":
        "The C-side counterpart of the sysutils entry above, and the same "
        "argument. <paths.h> is the POSIX header whose ENTIRE PURPOSE is to "
        "define _PATH_TMP \"/tmp/\" (and _PATH_UTMP, _PATH_WTMP, "
        "_PATH_VARTMP). The literal is the standard's, not a scratch file a "
        "test writes: privatising it would make the header wrong. Added by "
        "a11f28a92 on 2026-08-31, which is when this guard went red and took "
        "tools-devtest#00 with it. FILE-scoped on purpose — putting \"/tmp/\" "
        "in ALLOWED_PATHS would exempt the bare prefix everywhere and gut the "
        "guard for every real test.",
}
ALLOWED_PATHS = {
    "/tmp/none.xml":
        "test_xmlconf loads a file that must not exist, and prints its name",
    "/tmp/c_nohost_headers.landlock":
        "the test asserts that a sandboxed child may NOT create it",
    "/tmp/pxxmksts":
        "the prefix c_crtl_mkstemps compares a mkstemps result with",
    "/tmp/test_nilpy_sqlite_crud.db":
        "PINNED: the recipe names it too, so recipe and source must agree",
    "/tmp/pxx_lua_input.lua":
        "PINNED: same — test/lua/runner.c and the Makefile share the name",
    "/tmp/a":
        "NEVER OPENED: an ARGUMENT to pathname2url/url2pathname in "
        "test/lib_mimic_urllib_request_pathname.npy, which converts strings and "
        "touches no filesystem. Verified 2026-09-12: that source has no open(), "
        "no urlopen/urlretrieve and no os.* call, so two concurrent runs cannot "
        "share anything. The path is DATA under test, and its literal spelling "
        "is the point — these rows diff against CPython's own output, so "
        "reading the directory from the environment would change what is being "
        "compared and assert nothing about the conversion.",
    "/tmp/a.db":
        "NEVER OPENED: same source, same reason — a pathname2url argument.",
    "/tmp/lekkerzeilen world.db":
        "NEVER OPENED: same source; this row exists for the SPACE in the name, "
        "which is what it asserts gets percent-encoded.",
}

# ---------------------------------------------------------------------------
# THE SECOND CHECK: a test that stopped SAYING /tmp but still writes there.
#
# The scan above only proves a source contains no `/tmp` literal. That is not
# the same as isolating, and the gap is not theoretical -- it is what this
# guard's own advice produced.
#
# testmgr launches every job through an environment ALLOWLIST (`ENV_ALLOW`,
# `ENV_ALLOW_PREFIXES` = PXX_/TESTMGR_/LC_/QEMU_), deliberately, so a job starts
# from a declared environment. `TESTTMP` is in neither, so it does NOT reach the
# job. A test that reads only `$TESTTMP` therefore takes its fallback under
# testmgr -- `/tmp`, or `GetTempDir` which is `/tmp` when TMPDIR is unset -- and
# lands on exactly the shared path the literal was rejected for. Guard green,
# collision intact.
#
# `TESTMGR_TMP` survives, by the TESTMGR_ prefix, and testmgr already sets it
# per run to a pid-keyed directory it creates. So the order that works
# everywhere is TESTMGR_TMP, then TESTTMP (the plain-`make` path), then the
# default -- which keeps a bare run byte-identical.
#
# bug-t-the-hardcoded-tmp-guard-recommends-a-variable-testmgr-strips.
#
# WHAT THIS CHECKS, EXACTLY: the ENV READS in a file, in source order. Not bare
# mentions -- the worked example below discusses both variables at length in a
# comment and would fail a mention-based test while being the correct pattern.
# Reads are found by the accessor call, so a comment cannot satisfy or break it.
ENV_READ_RE = re.compile(
    r"""(?:GetEnvironmentVariable|GetEnv|getenv|os\.environ\.get|os\.getenv"""
    r"""|environ\.get|environ)\s*[\(\[]\s*["']([A-Za-z_][A-Za-z0-9_]*)["']""")

# A RATCHET, exactly like KNOWN above, and for the same reason: these five are
# not defects, they are what this guard ASKED FOR, faithfully. Failing them
# today would red the fleet over sources that belong to other lanes, and a red
# ratchet is a disabled ratchet. They are listed, they are green, and anything
# NEW that reads $TESTTMP without $TESTMGR_TMP fails.
#
# The owning lane is named so the fix has an address; each is one line to remove
# once its lane converts it.
KNOWN_ENV_ONLY = {
    "test/lib_ioresult_fpc_codes.pas":       "B (lib_* RTL test)",
    "test/lib_text_seek_rename.pas":         "B (lib_* RTL test)",
    "test/lib_textreadnumtok.pas":           "B (lib_* RTL test)",
    "test/test_read_text_char.pas":          "P (Pascal frontend test)",
    "test/test_read_text_value_cursor.pas":  "P (Pascal frontend test)",
}

KNOWN = {
    # test/cdup.c
    ("test/cdup.c", "/tmp/pxx_dup_probe.txt"),
    # test/cfile_stdio_b87.c
    ("test/cfile_stdio_b87.c", "/tmp/pxx_crtl_file_stdio_b87.txt"),
    # test/cfileops.c
    ("test/cfileops.c", "/tmp/pxx_fops_probe"),
    ("test/cfileops.c", "/tmp/pxx_fops_probe/hard.txt"),
    ("test/cfileops.c", "/tmp/pxx_fops_probe/orig.txt"),
    ("test/cfileops.c", "/tmp/pxx_fops_probe/sym.txt"),
    ("test/cfileops.c", "/tmp/pxx_no_such_dir_zz"),
    # test/cjson/runner.c
    ("test/cjson/runner.c", "/tmp/pxx_cjson_input.json"),
    # test/cposix_io.c
    ("test/cposix_io.c", "/tmp/pxx_cposix_io.txt"),
    # test/crtl_lfs64_aliases_b234.c
    ("test/crtl_lfs64_aliases_b234.c", "/tmp/pxx_crtl_lfs64_b234.tmp"),
    # test/crtl_libc_oracle.c
    ("test/crtl_libc_oracle.c", "/tmp/crtl_stdio_probe.txt"),
    # test/crtl_posix_io_leaf_b238.c
    ("test/crtl_posix_io_leaf_b238.c", "/tmp/pxx_crtl_posix_io_b238.dir"),
    ("test/crtl_posix_io_leaf_b238.c", "/tmp/pxx_crtl_posix_io_b238.tmp"),
    ("test/crtl_posix_io_leaf_b238.c", "/tmp/pxx_no_such_file_b238"),
    # test/crtl_stat_errno_enoent_b235.c
    ("test/crtl_stat_errno_enoent_b235.c", "/tmp/pxx_b235_no_such_dir_zzz/nope.file"),
    # test/csqlite_file_probe.c
    ("test/csqlite_file_probe.c", "/tmp/pxx_sqlite_file_probe.db"),
    # test/cstat_fields.c
    ("test/cstat_fields.c", "/tmp/pxx_stat_probe"),
    ("test/cstat_fields.c", "/tmp/pxx_stat_probe/f.txt"),
    ("test/cstat_fields.c", "/tmp/pxx_stat_probe/h.txt"),
    ("test/cstat_fields.c", "/tmp/pxx_stat_probe/sub"),
    # test/lib_directory.pas
    ("test/lib_directory.pas", "/tmp/pxx_dir_suite"),
    ("test/lib_directory.pas", "/tmp/pxx_dir_suite/alpha.txt"),
    ("test/lib_directory.pas", "/tmp/pxx_dir_suite/child"),
    # test/lib_fpc_surface_2026_08.pas
    ("test/lib_fpc_surface_2026_08.pas", "/tmp/lib_fpcsurf_a.txt"),
    ("test/lib_fpc_surface_2026_08.pas", "/tmp/lib_fpcsurf_b.txt"),
    ("test/lib_fpc_surface_2026_08.pas", "/tmp/lib_fpcsurf_c.txt"),
    ("test/lib_fpc_surface_2026_08.pas", "/tmp/lib_fpcsurf_d.txt"),
    # test/lib_platform.pas
    ("test/lib_platform.pas", "/tmp/pxx_pal_platform.txt"),
    ("test/lib_platform.pas", "/tmp/pxx_pal_platform_dir"),
    ("test/lib_platform.pas", "/tmp/pxx_pal_platform_renamed.txt"),
    # test/lib_platform_esp.pas
    ("test/lib_platform_esp.pas", "/tmp/no-host-fallback"),
    ("test/lib_platform_esp.pas", "/tmp/no-host-fallback-2"),
    ("test/lib_platform_esp.pas", "/tmp/no-host-fallback-dir"),
    # test/lib_textfile.pas
    ("test/lib_textfile.pas", "/tmp/pxx_lib_textfile.txt"),
    # test/lib_textreadchar.pas
    ("test/lib_textreadchar.pas", "/tmp/lib_textreadchar_1.txt"),
    ("test/lib_textreadchar.pas", "/tmp/lib_textreadchar_2.txt"),
    ("test/lib_textreadchar.pas", "/tmp/lib_textreadchar_3.txt"),
    # test/lua/files.lua
    ("test/lua/files.lua", "/tmp/pxx_lua_file_api.txt"),
    # test/test_cross_sysopen_family.pas
    ("test/test_cross_sysopen_family.pas", "/tmp/frankonpiler_sysopen_family.tmp"),
    # test/test_nilpy_bare_genexpr_arguments.npy
    ("test/test_nilpy_bare_genexpr_arguments.npy", "/tmp/pxx_gx_probe.txt"),
    # test/test_nilpy_file_close_readlines.npy
    ("test/test_nilpy_file_close_readlines.npy", "/tmp/pxx_test_close_readlines.txt"),
    # test/test_nilpy_file_read_follows_the_mode.npy
    ("test/test_nilpy_file_read_follows_the_mode.npy", "/tmp/pxx_nilpy_read_mode.txt"),
    # test/test_nilpy_file_write_text.npy
    ("test/test_nilpy_file_write_text.npy", "/tmp/pxx_test_write_append.txt"),
    ("test/test_nilpy_file_write_text.npy", "/tmp/pxx_test_write_text.txt"),
    ("test/test_nilpy_file_write_text.npy", "/tmp/pxx_test_write_text2.txt"),
    ("test/test_nilpy_file_write_text.npy", "/tmp/pxx_test_write_text3.txt"),
    ("test/test_nilpy_file_write_text.npy", "/tmp/pxx_test_write_text5.txt"),
    # test/test_nilpy_file_writelines.npy
    ("test/test_nilpy_file_writelines.npy", "/tmp/pxx_test_writelines.txt"),
    # test/test_nilpy_json_module.npy
    ("test/test_nilpy_json_module.npy", "/tmp/pxx_test_json_module.json"),
    # test/test_nilpy_len_of_a_file_read.npy
    ("test/test_nilpy_len_of_a_file_read.npy", "/tmp/test_nilpy_len_read.txt"),
    # test/test_nilpy_open_one_class_every_mode.npy
    ("test/test_nilpy_open_one_class_every_mode.npy", "/tmp/pxx_test_open_one_class.txt"),
    # test/test_nilpy_os_path_more.npy
    ("test/test_nilpy_os_path_more.npy", "/tmp/pxx_osp_test.txt"),
    # test/test_nilpy_oserror_class_and_message.npy
    ("test/test_nilpy_oserror_class_and_message.npy", "/tmp/b"),
    # test/test_nilpy_typeerror_is_catchable.npy
    ("test/test_nilpy_typeerror_is_catchable.npy", "/tmp/pxx_absent_file_zz.txt"),
    # test/test_nilpy_with_name_reuse.npy
    ("test/test_nilpy_with_name_reuse.npy", "/tmp/pxx_test_with_name_reuse.txt"),
    # test/test_nilpy_with_protocol.npy
    ("test/test_nilpy_with_protocol.npy", "/tmp/test_nilpy_with_protocol.txt"),
    # test/test_nilpy_write_overload_by_arg_type.npy
    ("test/test_nilpy_write_overload_by_arg_type.npy", "/tmp/pxx_test_write_overload.txt"),
    # test/test_sqlite_crud.pas
    ("test/test_sqlite_crud.pas", "/tmp/test_sqlite_crud26.db"),
    # test/test_textfile.pas
    ("test/test_textfile.pas", "/tmp/test_textfile_data26.txt"),
    # test/test_textfile_in_unit.pas
    ("test/test_textfile_in_unit.pas", "/tmp/pxx_textfile_unit_test.txt"),
    # test/test_writeln_text_char.pas
    ("test/test_writeln_text_char.pas", "/tmp/test_writeln_text_char.txt"),
}


def tmp_env_reads(text):
    """The temp-dir variables this source READS, in source order. -> [str]

    Reads, not mentions: found by the accessor call, so a comment explaining the
    rule neither satisfies nor breaks it. The worked example discusses both
    variables at length above the code that reads them.
    """
    return [m.group(1) for m in ENV_READ_RE.finditer(text)
            if m.group(1) in ("TESTTMP", "TESTMGR_TMP")]


def isolates(text):
    """Does this source get a private directory under testmgr? -> bool

    True when it reads no temp variable at all (it is not asking for one), or
    when the FIRST one it reaches for is TESTMGR_TMP — the only one that
    survives testmgr's environment allowlist.

    Order is what is checked, not presence: a source that reads TESTTMP first
    and TESTMGR_TMP as its fallback gets nothing from the first read under
    testmgr and then does the right thing, which works — but it also works when
    the order is reversed, and reversed is the order that also works under plain
    `make`. Requiring TESTMGR_TMP first is therefore the rule that has one
    answer everywhere, which is the property the allowlist took away.
    """
    reads = tmp_env_reads(text)
    return not reads or reads[0] == "TESTMGR_TMP"


# The remedy, in the ONE place authors read it. Order matters and is the whole
# correction: TESTMGR_TMP survives testmgr's allowlist, TESTTMP survives plain
# `make`, and the default keeps a bare run byte-identical to the literal.
ADVICE = """
Read the directory from the environment, in this order:

  Pascal:  dir := GetEnvironmentVariable('TESTMGR_TMP');
           if dir = '' then dir := GetEnvironmentVariable('TESTTMP');
           if dir = '' then dir := '/tmp';          { or GetTempDir }

  C:       const char *dir = getenv("TESTMGR_TMP");
           if (!dir) dir = getenv("TESTTMP");
           if (!dir) dir = "/tmp";

  NilPy:   dir = os.environ.get('TESTMGR_TMP') or os.environ.get('TESTTMP') or '/tmp'

TESTMGR_TMP FIRST: testmgr launches jobs through an environment allowlist
(ENV_ALLOW / ENV_ALLOW_PREFIXES = PXX_ TESTMGR_ LC_ QEMU_), so $TESTTMP alone
does not reach the job and its fallback is the shared path this guard rejected
the literal for. TESTMGR_TMP is set per run to a pid-keyed directory testmgr
creates. TESTTMP second: it is what `make test TESTTMP=$(mktemp -d)` exports.
The default keeps a bare run byte-identical.

Worked example: test/test_nilpy_class_named_like_an_rtl_record.npy.
Or add the path to ALLOWED_PATHS with a reason.
"""


def report(what, rows):
    """Print the findings LAST, and end with a line carrying their COUNT.

    Not cosmetic, and measured 2026-09-20. `make tools-devtest` captures each
    failing guard as `tail -25` (twice — once to the terminal, once to the reds
    log), and this script used to print its findings FIRST and then 22 lines of
    remedy, so the window held the remedy and only as many findings as fitted.

    WHAT THAT COST AT THE THREE-FINDING MARK, MEASURED BY REPLAY -- the old
    script and the three offending sources restored from `0ae279ae9`, run with
    stdout REDIRECTED TO A FILE exactly as the recipe does it:

        findings                     1    2    3    4
        lines in the log file       26   27   28   29
        findings surviving tail -25  1    2    2    2

    At three the log is 28 lines, `tail -25` drops the blank, the FAIL header
    AND THE FIRST FINDING ROW, and the two survivors are the two later files.
    test/lib_findfirst.pas is what went, and a census of that block duly
    reported two offenders where there were three. Rows start being lost at
    THREE.

    MEASURE THE FILE, NOT A CAPTURE OF IT. An earlier replay of this same
    question used `out=$(python3 ...)` and `printf '%s\n' "$out" | tail -25`,
    and got the opposite answer. Command substitution strips trailing newlines;
    the final `print(ADVICE)` emits a trailing blank line; so the reconstructed
    stream is 27 lines where the file is 28. `tail -25` of 27 keeps the first
    finding and `tail -25` of 28 does not. ONE LINE INVERTED THE VERDICT, and
    every row of that table was off by one in the same direction, which made it
    look internally consistent. Whenever the quantity under test is a length,
    a count or an offset, use `wc -l < file`, never `echo "$var" | wc -l`.

    THE TELL IS THAT THERE IS NO TELL: a truncated tail is a complete-looking
    report. Nothing errors and nothing says "3 of 2 shown"; the block ends on a
    tidy line because the remedy is fixed-length prose. Note also that the
    block is EXACTLY 25 lines whenever this script fails at all, so its length
    tells a reader only that it failed -- not that anything was dropped.

    THE DISCHARGE IS ORDER, NOT A BIGGER WINDOW. Every capture layer anyone
    wraps this in — tail, a terminal scrollback, a tstate excerpt — keeps the
    END. So the findings go last and the remedy goes above them, where losing it
    costs a reader nothing they cannot re-derive by running the script. The
    trailing COUNT line then makes truncation detectable even if the list itself
    is longer than the window: a reader who sees 12 rows under a line saying 30
    knows to run the script directly.

    The aggregate already applies this one level up — Makefile:39302 repeats the
    failing script NAMES after the loop "so the log TAIL names them". Fixing the
    outer instance is exactly what made this inner one look handled.
    """
    print("  ---- the %d %s, LAST so a `tail` keeps them:" % (len(rows), what))
    for line in rows:
        print(line)
    print("FAIL: %d %s, listed above." % (len(rows), what))


def unique_per_run(path):
    """Is this a name no second run can get? -> bool

    An mkstemp/mkdtemp template, which the C library fills in, or a name with a
    %d in it, which every source here fills with the process id.
    """
    return "XXXXXX" in path or "%d" in path


def main():
    seen, unlisted = set(), []
    for r in ROOTS:
        for p in sorted((ROOT / r).rglob("*")):
            if p.suffix not in EXTS or not p.is_file():
                continue
            rel = str(p.relative_to(ROOT))
            if rel in ALLOWED_FILES:
                continue
            try:
                text = p.read_text(errors="replace")
            except OSError:
                continue
            for q in sorted(set(PAT.findall(text))):
                if q in ALLOWED_PATHS or unique_per_run(q):
                    continue
                if (rel, q) in KNOWN:
                    seen.add((rel, q))
                else:
                    unlisted.append((rel, q))

    fixed = sorted(KNOWN - seen)
    for rel, q in fixed:
        print("  ok   %s no longer hardcodes %s — remove it from KNOWN" % (rel, q))

    env_only, env_seen = [], set()
    for r in ROOTS:
        for p in sorted((ROOT / r).rglob("*")):
            if p.suffix not in EXTS or not p.is_file():
                continue
            rel = str(p.relative_to(ROOT))
            try:
                text = p.read_text(errors="replace")
            except OSError:
                continue
            if isolates(text):
                continue
            if rel in KNOWN_ENV_ONLY:
                env_seen.add(rel)
            else:
                env_only.append(rel)
    env_fixed = sorted(set(KNOWN_ENV_ONLY) - env_seen)
    for rel in env_fixed:
        print("  ok   %s now reads $TESTMGR_TMP first — remove it from "
              "KNOWN_ENV_ONLY" % rel)

    if unlisted:
        print("\nFAIL: new hardcoded /tmp path(s) in compiled test sources. These "
              "are written at RUNTIME, so no Makefile sweep reaches them and "
              "testmgr cannot privatize them — two concurrent runs share the file.")
        print(ADVICE)
        report("hardcoded /tmp path(s)",
               ["  %-52s %s" % (rel, q) for rel, q in unlisted])
        return 1

    if env_only:
        print("\nFAIL: source(s) that read $TESTTMP but never $TESTMGR_TMP. Under "
              "testmgr these are as collision-prone as the /tmp literal they "
              "replaced: the job environment is an ALLOWLIST (PXX_/TESTMGR_/LC_/"
              "QEMU_ plus a fixed set), TESTTMP is not in it, so the read returns "
              "nothing and the fallback lands on the shared path.")
        print(ADVICE)
        report("source(s) reading $TESTTMP without $TESTMGR_TMP",
               ["  %s" % rel for rel in env_only])
        return 1

    print("\n  ok   no unlisted hardcoded /tmp path (%d known, %d allowed file(s), "
          "%d allowed path(s))" % (len(KNOWN), len(ALLOWED_FILES), len(ALLOWED_PATHS)))
    print("  ok   no source reaches for $TESTTMP without $TESTMGR_TMP "
          "(%d known)" % len(KNOWN_ENV_ONLY))
    if fixed:
        print("  NOTE %d KNOWN entr(y/ies) above are stale — delete them so the "
              "ratchet keeps tightening" % len(fixed))
    if env_fixed:
        print("  NOTE %d KNOWN_ENV_ONLY entr(y/ies) above are stale — delete "
              "them too" % len(env_fixed))
    return 0


if __name__ == "__main__":
    sys.exit(main())
