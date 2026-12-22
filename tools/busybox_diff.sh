#!/usr/bin/env bash
# SPDX-License-Identifier: MPL-2.0
#
# busybox built by pxx from UNVENDORED upstream source, against a gcc-built
# binary of the same source -- on x86-64 and aarch64.
#
# Rung 1 (`--applets cat`) is the success criterion of
# feature-c-corpus-busybox-applet, made repeatable. Rung 2 (two or more
# applets, the default) is feature-c-corpus-busybox-multi-applet: it turns on
# the applet DISPATCH TABLE, which a single-applet build compiles out
# (NUM_APPLETS 1 sets SINGLE_APPLET_MAIN and there is no table at all).
#
# It is not a unit test: it needs a fetched and configured busybox tree, so it
# lives here rather than in `make test`.
#
# THREE BINARIES, TWO ORACLES. The subject is a unity translation unit built by
# pxx, once per target. The oracle is the SAME unity built by gcc. When the tree
# also has upstream's own separately-linked binary -- built by busybox's own
# Makefile from N separate .o files, which is a different build in every respect
# except the source -- that is compared too, and it is the stronger of the two:
# a unity build can share a mistake with itself, it cannot share one with a real
# link.
#
# THE ORACLE IS gcc AND UPSTREAM. If gcc cannot build the unity, that is a
# FAILURE of this harness and not a pass for pxx -- there is nothing to compare
# against, and reporting "no differences" would be true and worthless.
#
# A MISSING TREE IS AN ERROR, NOT A PASS. It exits non-zero and prints the one
# command that produces it. A harness that skips quietly when its subject is
# absent looks like coverage for as long as nobody checks
# (task-t-the-c-corpus-is-two-rungs-not-four-and-a-missing-tree-reports-pass).
#
# CONFIGURING IS OURS, NOT THE OPERATOR'S. A fetched tree is configured here,
# because the obvious recipe does not work: `make defconfig && make` fails on
# busybox 1.36.1 against a current kernel-headers package (networking/tc.c
# wants struct tc_cbq_lssopt, removed from <linux/pkt_sched.h>), which also
# rules out upstream's make_single_applets.sh -- it needs include/applets.h
# from a completed build. allnoconfig plus the applet list never compiles tc.c
# at all. The one non-obvious line is CONFIG_SH_IS_ASH: "sh" aliasing defaults
# to ash even with every applet off, so without turning it off the tree builds
# one applet more than was asked for.
#
# THE UNITY IS GENERATED FROM THE MAP, not maintained by hand. busybox decides
# which archive members a link pulls; busybox_unstripped.map records the answer;
# this reads it. The PREAMBLE -- the #defines that make a unity build equivalent
# to a real link, and the reason appletlib.c must come first -- is not
# duplicated here: it is read verbatim out of tools/busybox_cat_unity.c, which
# is where those facts are written down and where they stay.
#
# POSITIVE CONTROL. For the single-`cat` configuration the generated include
# list MUST equal the one in tools/busybox_cat_unity.c -- the 25 members rung 1
# was measured over. That is a case the generator can FAIL, asserted every run,
# so "the map-derived list looks plausible" is never the whole of the evidence.
# A generator with no case it must reject is not a generator, it is a printer.
#
# THE LAST LINE IS A POSITIVE TOKEN THIS SCRIPT EMITS ITSELF. If you do not see
# BUSYBOX-DIFF-COMPLETE you did not get a result, whatever the exit status says
# -- a status can come from a `;`-list's last command or a shell that never ran
# the body.
#
# usage: tools/busybox_diff.sh [--pinned] [--keep] [--targets "x86_64 aarch64"]
#                              [--applets "cat echo"]
#   --pinned    use stable_linux_amd64/default/pinned instead of compiler/pascal26
#   --build-only  NO ORACLE: build the pxx unity, print its applet list, run one
#               smoke applet, and copy the binary to --out DIR (default
#               ./busybox-pxx, one busybox_<target> per target; default target
#               x86_64 only). This is the release bundle's entry and it needs
#               NO gcc -- ON A CONFIGURED TREE. Configuring is busybox's own
#               `make' (kconfig + the link map the unity list is read from),
#               which needs a host C compiler; a tree that is already
#               configured for the requested applets skips it. The smoke is a
#               sanity check, not a comparison: the full differential is this
#               script without --build-only.
#   --keep      leave the work directory in place and print it
#   --usage     build in applet usage text (SHOW_USAGE, FEATURE_VERBOSE_USAGE);
#               off by default because it is size. A root filesystem wants it.
#   --interactive  line editing for sh/ash (FEATURE_EDITING, history, TAB
#               completion, fancy prompt, SIGWINCH): arrow keys at a console
#               shell. Off by default, because the harness keeps everything
#               interactive out of a byte-for-byte comparison; the ash cases
#               run scripts with no terminal, so they stay valid with it on.
#   --targets   space-separated target list (default: x86_64 aarch64)
#   --applets   space-separated applet list (default: cat echo -- rung 2).
#               A single applet reproduces rung 1 exactly.
#   --dce       add --dce to each per-TU compile in --separate mode. OPT-IN, and a
#               measurement switch rather than a default: --dce under --emit-obj
#               roots the pass at the object's EXPORTED symbols, and a C object
#               exports the whole crtl runtime WEAK (which is what lets two
#               objects link at all), so the pass can only drop what no export
#               reaches. Measured on a 3-TU C program at 39c7042211a7: 624856 ->
#               336016 linked, and the cost of separate compilation 242568 ->
#               42176. Ignored outside --separate: there are no objects to prune.
#   --shared-runtime  add --shared-runtime to each per-TU compile (with
#               --pxx-link): crtl is compiled once, into a runtime object that
#               pascal26 --link builds, caches and adds by itself, instead of
#               into every unit. decide-a-is-a-pxx-object-a-self-contained-runtime-or-a-translation-unit
#   --function-sections  add --function-sections to each per-TU compile, so every
#               function is its own section and a linker can drop the unreached
#               ones -- the crtl-per-object ticket's measurement switch. With
#               --freestanding the ld line gets --gc-sections to match, because
#               `pascal26 --link' (--pxx-link) collects sections by default and
#               the two are each other's oracle.
#   --freestanding  link the pxx objects with `ld -static -nostdlib' over our
#               own entry stub (tools/pxxcrt_x86_64.S) instead of `gcc', so the
#               result carries NO libc and no PT_INTERP. Implies --separate,
#               x86_64 only. THE POINT IS THE CLAIM, not the binary: measured
#               2026-09-16 over 28 busybox objects, pxx emits exactly two
#               relocation types (R_X86_64_PC32, R_X86_64_64) and of 70
#               undefined references NOT ONE is unsatisfied by another object
#               in the set -- so the `gcc' in the normal --separate link is a
#               linker DRIVER and the glibc it pulls is not load-bearing. This
#               mode makes that re-derivable in one command. It is scaffolding
#               for feature-a-pxx-cannot-link-its-own-objects, whose route 2 (a
#               pxx --link mode) removes the assembler and the stub together;
#               do not grow this into a linker.
#   --pxx-link  --freestanding with `pascal26 --link' as the linker instead of
#               `ld' + tools/pxxcrt_x86_64.S: no external linker, no assembler,
#               no stub file -- the linker supplies _start itself. Route 2 of
#               feature-a-pxx-cannot-link-its-own-objects. Same probe, same two
#               controls (no PT_INTERP; the entry is a `_start'), same cases,
#               so the ld run is its differential oracle.
#   --separate  build busybox the way BUSYBOX does -- one object per translation
#               unit and a real link -- instead of as a unity. Which targets it
#               can do is MEASURED per run by sep_probe, not stated here: this
#               line used to say "x86_64 only, because --emit-obj has no aarch64
#               object writer yet" and that had been false for two of the four
#               targets for days. See sep_probe for the three questions it asks.
#               This is a
#               STRICTLY STRONGER claim than the unity: it needs no include
#               ordering, no ASH_TEST exclusion, and no preamble tricks, so it
#               is the configuration that scales past the handful of applets a
#               unity can hold. It NO LONGER needs -Wl,-z,muldefs -- the link
#               at line ~1083 is a plain `gcc -o out obj/*.o'. Added in
#               3056e214c and REMOVED in 9e7c4cf8c -- the same commit that made
#               `static' emit LOCAL, which is what stopped the duplicate strong
#               definitions it was hiding; see
#               bug-a-every-object-defines-the-whole-of-crtl-globally-so-no-two-objects-link.
#               THAT BOUNDARY IS NOW BEHIND THE PIN AND THIS NOTE NO LONGER
#               DESCRIBES THE PIN. Measured 2026-09-02 at pin v399
#               (954adef93a7b), --separate --pinned FAILED to link on `multiple
#               definition of abort, abs, accept, ...' -- crtl's public
#               surface. That was never a harness bug: the flag was dropped on
#               the strength of a compiler change, so a compiler from BELOW
#               that change cannot build this mode. Re-measured 2026-09-04 by
#               franks-ab at pin v403 (c31d03b2...): --separate --pinned LINKS,
#               400 objects, plain `gcc -o out obj/*.o', no muldefs, PASS over
#               621 cases. The `static'-emits-LOCAL fix is in the pin.
#               KEEP BOTH SENTENCES: a --separate size compared across a pin
#               older than v403 is still comparing two different link modes,
#               and that is the part a reader needs when they find an old
#               number. Name the pin beside any --pinned result.
# THE ARTIFACT THIS LEAVES AT $WORK/pxx_<target> CANNOT ANSWER APPLET QUESTIONS
# ABOUT ITSELF, and it does not error when you ask. busybox enables the
# multiplexer only when argv[0] starts with `busybox', so `./pxx_x86_64 --list'
# replies `applet not found' -- an ANSWER, about a program running under the
# wrong name. Measured 2026-09-04 by franks-ab, who nearly recorded "our
# busybox has no ash" in a config decision from it; through a correctly named
# binary it has ash and 257 others. Ask $WORK/p_<target>/busybox instead.
#
# AND `busybox --list' DOES NOT LIST `busybox'. The $APPLETS list here does, so
# a case list built from --list is two cases short of this harness's own -- the
# two banner rows -- and the shortfall diffs as a subject failure rather than as
# a list mismatch. `{ --list; echo busybox; } | sort' is the equivalent set.
# env:
#   PXX_BUSYBOX_DIR   use this tree instead of library_candidates/busybox
#
# The tree is fetched by tools/install_lib_candidates.sh busybox and configured
# by this script; there is no manual step.

set -u

# ---- RUN FROM A SNAPSHOT OF THIS SCRIPT -------------------------------------
# /bin/sh reads a script INCREMENTALLY, not into memory, so anything that
# rewrites this file mid-run corrupts the run in progress. It does not error in
# a way you can recognise: it returns an rc no test in this harness can produce
# (rc=2 on three shards, 2026-09-02 -- a shell parse error wearing the shape of
# a verdict).
#
# The hazard is NOT limited to someone editing the harness on purpose. A run
# here takes minutes; in that window `tools/sync.sh` does a `pull --rebase`, so
# an agent committing entirely unrelated work rewrites this file under a peer's
# running shell. Measured 2026-09-04: frankc-af ran sync.sh TWICE during a
# 394-applet run and got away with it only because the edit had not been pushed
# yet -- its own words, "pure luck, not judgement". Telling every agent to
# remember this is a rule with nothing mechanical behind it, and a rule that
# must be remembered at the moment you are confident does not fire.
#
# So: copy ourselves out of the repo and exec the copy. From that point the
# file being read is not on any branch and no pull can reach it. The snapshot
# is unlinked immediately in the child -- the exec'd shell holds the fd, so the
# bytes survive the name -- which means it also cannot leak on any exit path,
# including a kill.
#
# ROOT is passed through because it is derived from $0, which the snapshot
# changes. That is the one thing this trick breaks and it is why the variable
# exists.
if [ -z "${BBDIFF_FROM_SNAPSHOT:-}" ]; then
  BBDIFF_ROOT="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
  _self="$(mktemp "${TMPDIR:-/tmp}/bbdiff-self-XXXXXX.sh")" || {
    printf 'busybox-diff: could not snapshot this script; refusing to run from the repo copy\n' >&2
    exit 1
  }
  cat -- "$0" > "$_self" || { printf 'busybox-diff: snapshot copy failed\n' >&2; exit 1; }
  BBDIFF_FROM_SNAPSHOT="$_self"
  export BBDIFF_FROM_SNAPSHOT BBDIFF_ROOT
  exec bash "$_self" "$@"
fi
# We are the snapshot. Drop the name; the open fd keeps the bytes.
unlink "$BBDIFF_FROM_SNAPSHOT" 2>/dev/null || :
#
# WHAT THIS DOES NOT COVER, said plainly so nobody reads it as more than it is:
# only THIS FILE is snapshotted. The compiler is snapshotted separately (see
# $CTEST below) but it resolves crtl as `<its own dir>/../lib/crtl/include',
# and the snapshot must live beside the original for exactly that reason -- so
# every TU in a run is compiled against the LIVE lib/crtl/include. Editing a
# crtl header mid-run therefore changes what the run measures, silently and
# without touching this file. Measured 2026-09-04: I rewrote
# lib/crtl/include/linux/if_vlan.h while a run of my own was compiling, having
# just landed the snapshot fix, and only noticed afterwards. Harmless that time
# -- the constants the run needed were unchanged -- which is the reason to
# write it down rather than the reason not to. lib/rtl is a compiler build
# input as well, so it has the same shape one level up.

ROOT="${BBDIFF_ROOT:-$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)}"
BB="${PXX_BUSYBOX_DIR:-$ROOT/library_candidates/busybox}"
CATUNITY="$ROOT/tools/busybox_cat_unity.c"
COMPILER="$ROOT/compiler/pascal26"
TARGETS="x86_64 aarch64"
APPLETS="cat echo"
KEEP=0
SEPARATE=0
FREESTANDING=0
PXXLINK=0
OBJFLAGS=""
FSECT=0
BUILDONLY=0
BOOUT=""
TARGETS_SET=0

while [ $# -gt 0 ]; do
  case "$1" in
    # The stable compiler: .../pinned in a checkout, compiler/pxx-x86_64 in a
    # release tarball (tools/pxx_stable.sh). Every target here is named
    # explicitly except x86_64, whose default IS x86-64, so the host flag that
    # helper can print is never needed.
    --pinned)  COMPILER="$("$ROOT/tools/pxx_stable.sh")" || exit 1; shift ;;
    --keep)    KEEP=1; shift ;;
    --targets) TARGETS="$2"; TARGETS_SET=1; shift 2 ;;
    --applets) APPLETS="$2"; shift 2 ;;
    --separate) SEPARATE=1; shift ;;
    --freestanding) FREESTANDING=1; SEPARATE=1; shift ;;
    --pxx-link) PXXLINK=1; FREESTANDING=1; SEPARATE=1; shift ;;
    --dce)     OBJFLAGS="$OBJFLAGS --dce"; shift ;;
    --function-sections) OBJFLAGS="$OBJFLAGS --function-sections"; FSECT=1; shift ;;
    --shared-runtime) OBJFLAGS="$OBJFLAGS --shared-runtime"; shift ;;
    --build-only) BUILDONLY=1; shift ;;
    --out)     BOOUT="$2"; shift 2 ;;
    --usage)   USAGE=1; shift ;;
    --interactive) INTERACTIVE=1; shift ;;
    *) printf 'busybox-diff: unknown argument %s\n' "$1" >&2; exit 2 ;;
  esac
done

die() { printf 'busybox-diff: %s\n' "$*" >&2; exit 1; }

[ -x "$COMPILER" ] || die "no compiler at $COMPILER"
if [ "$BUILDONLY" -eq 1 ]; then
  [ "$SEPARATE" -eq 0 ] || die "--build-only builds the unity; --separate links through a host toolchain and is a measurement mode"
  [ "$TARGETS_SET" -eq 1 ] || TARGETS="x86_64"
  [ -n "$BOOUT" ] || BOOUT="$PWD/busybox-pxx"
fi
[ -f "$CATUNITY" ] || die "no unity preamble source at $CATUNITY"

NAPPLETS=$(printf '%s\n' $APPLETS | wc -l)
[ "$NAPPLETS" -ge 1 ] || die "--applets needs at least one applet"

if [ ! -d "$BB" ]; then
  cat >&2 <<EOF
busybox-diff: no busybox tree at
  $BB
Fetch it with:
  tools/install_lib_candidates.sh busybox
This script configures and builds it; nothing else is needed.
EOF
  exit 1
fi

# ---- configure --------------------------------------------------------------
# ONE list, used both to configure the tree and to decide whether an existing
# tree already matches. Two copies is how the first two runs of this went wrong:
# the tree was configured for 3 applets with every ash feature off, the
# "already configured?" test only asked about the applet COUNT, so the
# reconfigure was skipped and the comparison would have run against a shell
# that cannot do arithmetic. Whatever configure_tree turns on, ash_features_ok
# must ask about -- including what it deliberately leaves OFF.
ASH_ON="FEATURE_SH_MATH FEATURE_SH_MATH_64 FEATURE_SH_MATH_BASE \
        ASH_ALIAS ASH_ECHO ASH_PRINTF ASH_CMDCMD \
        ASH_GETOPTS ASH_BASH_COMPAT ASH_INTERNAL_GLOB"
ASH_OFF="ASH_TEST ASH_RANDOM_SUPPORT ASH_JOB_CONTROL ASH_IDLE_TIMEOUT \
         ASH_MAIL ASH_EXPAND_PRMT FEATURE_EDITING FEATURE_SH_STANDALONE \
         FEATURE_SH_NOFORK"
# CONFIG_BUSYBOX is the `busybox` multiplexer applet itself. Off for a single
# applet (rung 1's configuration, unchanged); ON as soon as there is more than
# one, because `busybox <applet>` dispatch and `busybox --list` are half of what
# rung 2 exists to test -- the other half being argv[0].
# Every applet-name lookup below is `grep -qxF' -- FIXED string, whole line.
# An applet name is not a regex and two of busybox's are not even close: `['
# and `[[' made `grep -q "^# CONFIG_$A is not set$"' exit with
# "grep: Unmatched [", and the caller read that nonzero as "this busybox does
# not have that applet" and said so. The conclusion happened to be harmless and
# the reasoning was not measurement at all -- the instrument had failed
# syntactically and still answered. Measured 2026-09-02 by feeding this script
# the host's full `busybox --list'.
# ---- ONE RUN PER TREE, ENFORCED HERE RATHER THAN REMEMBERED ------------------
# THE busybox TREE IS SHARED MUTABLE STATE AND A SECOND RUN SILENTLY DESTROYS
# THE FIRST. Every run reconfigures $BB in place -- .config, include/autoconf.h,
# the lib.a archives -- so a second invocation regenerates autoconf.h under the
# first one's compile loop. Measured 2026-09-04, by this script's own author: a
# 394-applet run was 500 objects into its i386 leg when a three-applet run was
# started against the same tree, and the big run reported
#
#     error: stray token at top level (not a declaration): 'DEFINE_STRUCT_CAPS'
#     error: undeclared identifier passed as argument 3 of 'udhcp_str2optset'
#
# and went RED. Those messages are indistinguishable from a real C frontend
# regression -- they name a source file and a line and they are perfectly
# deterministic-looking -- and the run was simply reading a config that had been
# swapped underneath it. This is the file's own "DO NOT TOUCH THE INSTRUMENT
# WHILE IT IS MEASURING" rule, and discipline had already failed at it once, so
# it is a lock now.
#
# mkdir is the primitive because it is atomic on every filesystem this runs on;
# a `[ -e ] && exit' test is a race that loses exactly when two runs start
# together, which is the only case that matters. The lock lives BESIDE the tree
# rather than inside it, so it survives a `make distclean' in there and never
# becomes a file the configure step trips over.
BBLOCK="$BB.busybox-diff.lock"
# THE LOCK DIRECTORY IS ALWAYS EMPTY AND THE PID LIVES BESIDE IT. `mkdir' is the
# atomic primitive and `rmdir' is its inverse -- and rmdir REFUSES a directory
# with anything in it. Measured 2026-09-04: with the pid written INSIDE the
# lock, the stale-lock path printed `clearing a stale lock' and then
# `could not take the tree lock', because its own rmdir could not remove the
# directory it had just decided to reclaim. Releasing the lock at the end of a
# normal run had the same defect and would have leaked a lock per run. Keeping
# the directory empty means the release can never fail and needs no `rm -rf'.
BBPID="$BB.busybox-diff.lock.pid"
BBLOCK_HELD=""
if mkdir "$BBLOCK" 2>/dev/null; then
  BBLOCK_HELD=1
  printf '%s\n' "$$" > "$BBPID" 2>/dev/null || true
else
  holder="$(cat "$BBPID" 2>/dev/null || true)"
  # A STALE LOCK IS A REAL CASE AND MUST NOT NEED A HUMAN. A run killed with
  # SIGKILL leaves the directory behind, and a lock that can only be cleared by
  # hand is one people learn to delete on sight -- which is the same as not
  # having one. So the holder is checked, and only an ACTUALLY RUNNING process
  # blocks. An empty or unreadable pid file is treated as stale for the same
  # reason: refusing on a lock nobody can explain teaches the wrong reflex.
  if [ -n "$holder" ] && kill -0 "$holder" 2>/dev/null; then
    die "another busybox-diff (pid $holder) is using $BB right now.
  Two runs share one tree: each reconfigures it in place, so the second one
  rewrites include/autoconf.h under the first one's compile loop and BOTH
  results are worthless -- the first fails with what look like real compiler
  errors. Wait for it, or point PXX_BUSYBOX_DIR at a second tree."
  fi
  printf 'busybox-diff: clearing a stale lock at %s (holder pid %s is gone)\n' "$BBLOCK" "${holder:-unknown}"
  rmdir "$BBLOCK" 2>/dev/null
  mkdir "$BBLOCK" 2>/dev/null || die "could not take the tree lock at $BBLOCK"
  BBLOCK_HELD=1
  printf '%s\n' "$$" > "$BBPID" 2>/dev/null || true
fi
# The lock is taken HERE, before the first line that touches $BB, and not beside
# the EXIT trap further down. Measured 2026-09-04: with the lock installed after
# the trap, a refused second run had ALREADY run configure_tree -- it printed
# `configuring ... for applets: cat', rewrote .config and include/autoconf.h,
# and only then said it would not proceed. A lock taken after the damage is not
# a lock. The window before `trap cleanup EXIT' is installed can leave the
# directory behind on an early die; the holder-pid check above is what makes
# that recoverable without a human.

configure_tree() {
  local log="$1" a
  printf 'busybox-diff: configuring %s for applets: %s\n' "$BB" "$APPLETS"
  (
    cd "$BB" || exit 1
    make allnoconfig >/dev/null 2>&1 || exit 1
    # Collect EVERY unmappable applet before giving up, rather than dying on
    # the first. The mapping here is a naive uppercase-and-underscore, and
    # busybox does not always agree with it -- `[' is CONFIG_TEST1, `sh' is
    # selected through SH_IS_*, several aliases live under a FEATURE_ knob of
    # the applet they alias. Exiting on the first one turns "which of these 274
    # names does this tree not know" into 274 sequential runs, each costing an
    # allnoconfig. The whole answer is in one pass over .config.
    unmapped=""
    for a in $APPLETS; do
      # `sh' has no CONFIG_SH; it is CONFIG_SH_IS_ASH, which REQUIRED_ON
      # carries when `sh' is asked for (see below).
      [ "$a" = sh ] && continue
      A=$(printf '%s' "$a" | tr 'a-z-' 'A-Z_')
      if grep -qxF "# CONFIG_$A is not set" .config; then
        sed -i "s/^# CONFIG_$A is not set\$/CONFIG_$A=y/" .config
      elif grep -qxF "CONFIG_$A=y" .config; then
        : # already on (allnoconfig left it on, or an earlier name selected it)
      else
        unmapped="$unmapped $a"
      fi
    done
    if [ -n "$unmapped" ]; then
      printf 'this busybox has no CONFIG_ symbol under the harness spelling for:%s\n' "$unmapped" >&2
      printf '(the mapping is uppercase-with-underscores; an applet whose knob is named differently -- `[` is CONFIG_TEST1, `sh` goes through SH_IS_*, aliases live under a FEATURE_ of the applet they alias -- has to be dropped from the list or spelled the way its Config.in spells it)\n' >&2
      exit 1
    fi
    if [ "$NAPPLETS" -gt 1 ]; then
      sed -i 's/^# CONFIG_BUSYBOX is not set$/CONFIG_BUSYBOX=y/' .config
    fi
    sed -i 's/^CONFIG_SH_IS_ASH=y$/# CONFIG_SH_IS_ASH is not set/' .config
    sed -i '/^# CONFIG_SH_IS_NONE is not set$/d' .config
    if printf '%s\n' $APPLETS | grep -qx sh; then
      # `sh' asked for BY NAME (a root filesystem needs /bin/sh for every
      # #!/bin/sh script): SH_IS_ASH, and sh is then in the applet table and in
      # the requested list alike, so the count still matches.
      sed -i '/^CONFIG_SH_IS_NONE=y$/d' .config
      sed -i 's/^# CONFIG_SH_IS_ASH is not set$/CONFIG_SH_IS_ASH=y/' .config
      printf '# CONFIG_SH_IS_NONE is not set\n' >> .config
    else
      printf 'CONFIG_SH_IS_NONE=y\n' >> .config
    fi
    # ash under allnoconfig is a SHELL THAT CANNOT DO ARITHMETIC: every ASH_*
    # and FEATURE_SH_MATH knob is off, so `echo $((1+1))` is a syntax error.
    # Comparing two builds of that is the guard-that-cannot-fail shape -- green,
    # and testing nothing a shell is for. Turn on what a real /bin/sh has,
    # MINUS everything nondeterministic or interactive, because this harness
    # compares transcripts byte for byte:
    #   ASH_RANDOM_SUPPORT   $RANDOM -- entropy
    #   ASH_JOB_CONTROL      scheduling order
    #   ASH_IDLE_TIMEOUT ASH_MAIL ASH_EXPAND_PRMT FEATURE_EDITING*
    #                        interactive-only, and EDITING reads the terminal
    #   FEATURE_SH_STANDALONE FEATURE_SH_NOFORK
    #                        change whether a child is a fork or an in-process
    #                        call, which is a different program, not a faster one
    if printf '%s\n' $APPLETS | grep -qx ash; then
      # ASH_TEST IS DELIBERATELY ABSENT, and it is the unity model's ceiling
      # rather than a preference. It pulls coreutils/test.c, which claims 6
      # ordinary identifiers through the same globals-macro pattern ash claims
      # 43 through, and the two collide in BOTH directions (measured, gcc):
      #   test.c first : ./coreutils/test.c:441 #define args (S.args)
      #                  breaks ash.c:12025 `union node *args, **app;'
      #   ash.c  first : ./shell/ash.c:495 #define arg0 (G_misc.arg0)
      #                  breaks test.c:897
      # No include order satisfies both, so this is the first thing rung 2 wants
      # that separate compilation is REQUIRED for, not merely tidier. Losing it
      # costs the `[' builtin, so the cases below use `case $((expr)) in' for
      # their conditions. echo.c and printf.c do NOT use the pattern (0 such
      # macros each), so ASH_ECHO/ASH_PRINTF stay on.
      for f in $ASH_ON; do
        sed -i "s/^# CONFIG_$f is not set\$/CONFIG_$f=y/" .config
      done
      for f in $ASH_OFF; do
        sed -i "s/^CONFIG_$f=y\$/# CONFIG_$f is not set/" .config
      done
    fi
    # USE_BB_CRYPT: busybox's own DES/MD5/SHA crypt, instead of libcrypt's.
    # su/login/passwd/chpasswd/sulogin/mkpasswd call crypt(), and with this off
    # the LINK needs -lcrypt -- which the gcc oracle can be given and pxx cannot,
    # because lib/crtl has no crypt. Linking the two sides against different
    # libraries would make the comparison meaningless even where it passed, and
    # dropping six applets to avoid one symbol would shrink the corpus for no
    # reason. Turning it on makes BOTH sides self-contained and adds busybox's
    # own crypt sources to the C the frontend has to compile, which is the point
    # of the corpus. Measured 2026-09-02: at 257 applets `crypt' was the ONLY
    # undefined symbol in the gcc oracle's 400-object link.
    sed -i 's/^# CONFIG_USE_BB_CRYPT is not set$/CONFIG_USE_BB_CRYPT=y/' .config
    # The applet-dependent knobs in REQUIRED_ON (mount's flags, stat -f).
    for f in $REQUIRED_ON; do
      [ "$f" = SH_IS_ASH ] && continue
      sed -i "s/^# CONFIG_$f is not set\$/CONFIG_$f=y/" .config
    done
    # A valued knob may not have a line yet (its parent was off), so drop
    # whatever is there and append it; oldconfig reads it from the file.
    for f in $REQUIRED_VAL; do
      sed -i -e "/^CONFIG_${f%%=*}=/d" -e "/^# CONFIG_${f%%=*} is not set\$/d" .config
      printf 'CONFIG_%s\n' "$f" >> .config
    done
    yes '' | make oldconfig >/dev/null 2>&1 || exit 1
    make -j"$(nproc 2>/dev/null || echo 4)"
  ) > "$log" 2>&1
}

want_num_applets() { printf '#define NUM_APPLETS %s\n' "$NAPPLETS"; }

# Whether the tree already matches what was asked for. The applet COUNT is not
# sufficient: a tree configured for `cat echo ash` with every ASH_* knob off has
# the right NUM_APPLETS and the wrong shell, and skipping the reconfigure on
# that basis is how the first run of this got a stub. Ask about the features too.
#
# THE COUNT IS NOT SUFFICIENT IN THE OTHER DIRECTION EITHER, and that half was
# missed when the ash half above was fixed. `cat echo ash ls` and
# `cat echo ash wc` are both NUM_APPLETS 4 with identical ash knobs, so a run
# asking for the second was served the first and never reconfigured. Measured
# 2026-09-01, and it silently turned a twelve-applet sweep into ONE applet
# measured twelve times -- twelve identical failures that looked like
# overwhelming agreement and were one data point. The identity of the applets
# is the thing being asked about, so ask about it.
# Which requested applets the configured tree does NOT have on. Prints them,
# one per line, so a failure can NAME the applet instead of only its count.
# `oldconfig' drops a knob whose dependencies are unmet, and it does so
# silently: asking for 141 applets and being handed 140 used to produce
# "reports #define NUM_APPLETS 140, not 141", which tells you that something
# was dropped and never which thing, so every diagnosis started with a manual
# bisect of the applet list. The information was always in .config.
missing_applets() {
  local a A
  [ -f "$BB/.config" ] || { printf '%s\n' $APPLETS; return 0; }
  for a in $APPLETS; do
    A="$(printf '%s' "$a" | tr 'a-z-' 'A-Z_')"
    grep -qxF "CONFIG_$A=y" "$BB/.config" || printf '%s\n' "$a"
  done
}

applets_ok() {
  local a A
  [ -f "$BB/.config" ] || return 1
  for a in $APPLETS; do
    A="$(printf '%s' "$a" | tr 'a-z-' 'A-Z_')"
    grep -qxF "CONFIG_$A=y" "$BB/.config" || return 1
  done
  # Nothing EXTRA needs no separate check: this asks that every requested
  # applet is on, and the NUM_APPLETS test beside it asks that the total is
  # exactly $NAPPLETS. All-present plus right-count is the exact set.
  return 0
}

# The applets this tree ACTUALLY builds, read out of the generated table rather
# than inferred from a count. NUM_APPLETS was a proxy and it is a lossy one:
# `busybox' is the multiplexer and has a CONFIG_ but no entry here, and an
# applet can have CONFIG_X=y and still produce no entry when every FEATURE_
# under it is off (measured: `tftp' with FEATURE_TFTP_GET/PUT both off). So a
# run asking for 259 names legitimately built 257 applets, and the count check
# called that "the tree has EXTRAS" -- a false sentence, in the direction that
# sends the reader looking for something that is not there. Read the table.
enabled_applets() {
  [ -f "$BB/include/applet_tables.h" ] || return 1
  awk '/^const char applet_names/,/^;/' "$BB/include/applet_tables.h" \
    | grep -oE '"[^"]+"' | tr -d '"' | grep -vx '\\0' | sed '/^$/d' | LC_ALL=C sort -u
}

# `busybox' is the multiplexer, not an applet entry -- comparing with it in
# reports a phantom missing applet on every multi-applet run.
# IMPLIED_APPLETS: names a REQUIRED_ON knob adds to the table by itself (`[`
# and `[[` come with test's TEST1/TEST2), so the table check expects them.
requested_applets() { printf '%s\n' $APPLETS $IMPLIED_APPLETS | grep -vx busybox | LC_ALL=C sort -u; }

# Does the built table hold exactly what was asked for? This replaces both the
# NUM_APPLETS equality and applets_ok: it answers the same question about the
# same population, by name and in both directions.
applet_table_matches() {
  local e r n num
  e="$(enabled_applets)" || return 1
  # POSITIVE CONTROL on our own reader before trusting its output: the table
  # says how many applets it holds, and if this extraction does not agree with
  # that number then it is not reading the table, and a diff built from it
  # would name the wrong applets with total confidence. (It did: the first
  # version of this counted the "\0" separator as an applet.)
  n=$(printf '%s\n' "$e" | grep -c .)
  num=$(sed -n 's/^#define NUM_APPLETS //p' "$BB/include/applet_tables.h" | tr -d '[:space:]')
  [ -n "$num" ] || return 1
  [ "$n" = "$num" ] || die "applet-table reader is broken: it found $n names where the table declares NUM_APPLETS $num. Every applet diagnosis below would be built on that, so this stops here rather than naming applets it cannot know."
  r="$(requested_applets)"
  [ "$e" = "$r" ]
}

# Knobs this harness turns on for EVERY run, independent of the applet list.
# They need their own staleness test: a tree configured before one of them was
# added has the right applets and the wrong build, and the applet comparison
# above cannot see that.
REQUIRED_ON="USE_BB_CRYPT"
# And knobs an APPLET needs to do its job on a real root filesystem (Nilix's
# initramfs -> disk root, 2026-11-12), on only when that applet is asked for:
#   mount  FEATURE_MOUNT_FLAGS -- without it `mount --move/--bind' reach the
#          kernel as option TEXT, and a directory source is then MS_BIND, so an
#          initramfs cannot hand /dev and /proc over to switch_root;
#   stat   FEATURE_STAT_FILESYSTEM -- `stat -f';
#   sh     SH_IS_ASH -- /bin/sh, without which every #!/bin/sh script fails.
#   stat   also FEATURE_STAT_FORMAT -- `stat -c FORMAT', which scripts lean on.
#   dd     FEATURE_DD_IBS_OBS -- conv= (notrunc, sync, noerror), iflag=/oflag=,
#          ibs=/obs=; without it `dd ... conv=notrunc' exits 1 before any I/O
#          (Nilix's sparse-file disk test, 2026-11-13).
#   test   TEST1 TEST2 FEATURE_TEST_64 -- the `[' and `[[' spellings, which
#          scripts use far more than `test' itself, and 64-bit comparisons.
#   od     DESKTOP -- the POSIX od (-A, -t, -N, -j); without it od is the
#          old fixed-format one and `od -An -tx1' fails. DESKTOP is global
#          (it also widens ps, cpio, ...), so it rides on od being asked for.
#   ping   FEATURE_FANCY_PING -- without it ping takes NO options at all
#          (argv[1] is the host, "HOST is alive!"), so `ping -c 1 -W 1 H'
#          says "bad address '-c'". One knob for ping and ping6 (Nilix's
#          network tests, 2026-11-15).
#   sh/ash with --interactive: line editing -- FEATURE_EDITING (arrow
#          keys; without it they print escape codes), its history (255
#          lines, saved), TAB completion, the fancy prompt (\u \w in PS1) and
#          SIGWINCH, plus the two numeric knobs in REQUIRED_VAL. Opt-in (see
#          ASH_OFF): the ash cases run scripts, not a terminal, so they do
#          not exercise it; the Nodisx console shell does (2026-11-15).
#   head/tail  FEATURE_FANCY_HEAD/TAIL -- -c, -q, -v and multiplier suffixes.
#   md5sum/sha1sum/sha256sum/sha512sum/sha3sum  FEATURE_MD5_SHA1_SUM_CHECK --
#          `-c FILE', checking a list of sums; without it -c is refused and
#          Nodisx package installs (which verify with `sha256sum -c') fail
#          (2026-12-10).
#   tar    FEATURE_TAR_LONG_OPTIONS + LONG_OPTS -- `--strip-components=N'
#          (and tar's other long options); without them tar says
#          "unrecognized option '--strip-components'" and every
#          tools/nodisx/*/onsite.sh unpack fails on the Nodisx userland
#          (2026-12-11). LONG_OPTS is global: the other applets take their
#          long options too.
#   tar    FEATURE_TAR_OLDGNU_COMPATIBILITY -- v7-format headers (no ustar
#          magic): make-4.4.1, xz-5.6.3 and dosfstools-4.2 tarballs said
#          "invalid tar magic". FEATURE_TAR_GNU_EXTENSIONS -- GNU long-name
#          'L' entries: busybox's own tarball said "unknown typeflag: 0x4c"
#          (2026-12-11, a Nodisx session).
# --usage adds SHOW_USAGE + FEATURE_VERBOSE_USAGE: an applet's usage text,
# which allnoconfig drops, so a refused invocation exits 1 SILENTLY (Nilix's
# switch_root "NEW_ROOT must be a mountpoint" was invisible). Opt-in, for a
# root-filesystem build, because it is size.
for _pair in mount:FEATURE_MOUNT_FLAGS stat:FEATURE_STAT_FILESYSTEM stat:FEATURE_STAT_FORMAT sh:SH_IS_ASH dd:FEATURE_DD_IBS_OBS test:TEST1 test:TEST2 test:FEATURE_TEST_64 od:DESKTOP ping:FEATURE_FANCY_PING ping6:FEATURE_FANCY_PING \
             head:FEATURE_FANCY_HEAD tail:FEATURE_FANCY_TAIL \
             md5sum:FEATURE_MD5_SHA1_SUM_CHECK sha1sum:FEATURE_MD5_SHA1_SUM_CHECK \
             sha256sum:FEATURE_MD5_SHA1_SUM_CHECK sha512sum:FEATURE_MD5_SHA1_SUM_CHECK \
             sha3sum:FEATURE_MD5_SHA1_SUM_CHECK tar:LONG_OPTS tar:FEATURE_TAR_LONG_OPTIONS \
             tar:FEATURE_TAR_OLDGNU_COMPATIBILITY tar:FEATURE_TAR_GNU_EXTENSIONS; do
  printf '%s\n' $APPLETS | grep -qx "${_pair%%:*}" && REQUIRED_ON="$REQUIRED_ON ${_pair#*:}"
done
# Knobs with a VALUE (NAME=VALUE), set the same way and checked the same way.
REQUIRED_VAL=""
if [ "${INTERACTIVE:-0}" = 1 ] && printf '%s\n' $APPLETS | grep -qxE 'sh|ash'; then
  ASH_OFF=$(printf '%s\n' $ASH_OFF | grep -vx FEATURE_EDITING | tr '\n' ' ')
  REQUIRED_ON="$REQUIRED_ON FEATURE_EDITING FEATURE_EDITING_SAVEHISTORY FEATURE_TAB_COMPLETION FEATURE_EDITING_FANCY_PROMPT FEATURE_EDITING_WINCH"
  REQUIRED_VAL="FEATURE_EDITING_MAX_LEN=1024 FEATURE_EDITING_HISTORY=255"
fi
IMPLIED_APPLETS=""
printf '%s\n' $APPLETS | grep -qx test && IMPLIED_APPLETS='[ [['
[ "${USAGE:-0}" = 1 ] && REQUIRED_ON="$REQUIRED_ON SHOW_USAGE FEATURE_VERBOSE_USAGE"
required_knobs_ok() {
  local f
  [ -f "$BB/.config" ] || return 1
  for f in $REQUIRED_ON; do grep -qxF "CONFIG_$f=y" "$BB/.config" || return 1; done
  for f in $REQUIRED_VAL; do grep -qxF "CONFIG_$f" "$BB/.config" || return 1; done
  return 0
}

ash_features_ok() {
  local f
  printf '%s\n' $APPLETS | grep -qx ash || return 0
  [ -f "$BB/.config" ] || return 1
  for f in $ASH_ON;  do grep -qxF "CONFIG_$f=y" "$BB/.config" || return 1; done
  for f in $ASH_OFF; do grep -qxF "CONFIG_$f=y" "$BB/.config" && return 1; done
  return 0
}

if [ ! -f "$BB/include/applet_tables.h" ] \
   || ! applet_table_matches \
   || ! required_knobs_ok \
   || ! ash_features_ok \
   || ! grep -qx "$(printf '#define ENABLE_BUSYBOX %s' "$([ "$NAPPLETS" -gt 1 ] && echo 1 || echo 0)")" "$BB/include/autoconf.h"; then
  CFGLOG="${TMPDIR:-/tmp}/bbdiff-configure.log"
  # Report the FIRST compiler errors, not the last 20 lines. A configure that
  # dies inside busybox's own gcc build keeps going after the first failure, so
  # the tail is whatever compiled last -- measured 2026-09-02 with `tc' in the
  # applet list: the tail showed `AR libbb/lib.a' and three -Wunused-result
  # warnings while the actual cause, "networking/tc.c:236: error: TCA_CBQ_MAX
  # undeclared", sat at line 491 of 769. A diagnostic that prints the wrong end
  # of the log is worse than none: it looks like an answer.
  # CONFIGURING NEEDS A HOST C COMPILER, even under --build-only: it is
  # busybox's own `make' (kconfig's conf, fixdep, the applet tables and the
  # link map the unity list is read from), and that Makefile calls gcc. pxx
  # compiles kconfig's conf itself since bf4caf68c9, but the rest of the step is
  # a gcc build. So a tree is configured ONCE where a compiler exists, and every
  # --build-only run after that needs none. Say so instead of dying in make.
  if [ "$BUILDONLY" -eq 1 ] && ! command -v gcc >/dev/null 2>&1; then
    die "the tree at $BB is not configured for applets [$APPLETS], and configuring needs a host C compiler (busybox's own make calls gcc). Run this once with a compiler on PATH; after that --build-only needs none."
  fi
  configure_tree "$CFGLOG" || {
    if grep -qE '(error:|Error [0-9])' "$CFGLOG"; then
      printf 'first errors in the configure log:\n' >&2
      grep -nE '(error:|Error [0-9])' "$CFGLOG" | head -8 >&2
      printf '(and the files they are in -- an applet whose sources do not build with the HOST gcc against THIS kernel'"'"'s headers has to come off the list; that is a busybox/host mismatch, not a pxx defect)\n' >&2
      printf 'files: %s\n' "$(grep -oE '^[A-Za-z0-9_./-]+\.[ch]:[0-9]+:[0-9]+: error:' "$CFGLOG" | cut -d: -f1 | sort -u | tr '\n' ' ')" >&2
    else
      tail -20 "$CFGLOG" >&2
    fi
    die "could not configure the tree (log: $CFGLOG)"
  }
  if ! applet_table_matches; then
    # LC_ALL=C ON BOTH THE SORTS AND THE comm, AND IT IS THE ANSWER THAT WAS
    # WRONG, NOT JUST THE WARNING. Under en_US.UTF-8 `sort' collates with
    # punctuation ignored at the primary level, so `run-init' lands between
    # `runcon' and `runlevel'; comm then walks the two streams expecting its
    # own order, prints "file 1 is not in sorted order" on stderr, AND KEEPS
    # GOING with a merge that has desynchronised. Measured 2026-09-02 on the
    # 420-applet set: `run-init' and `run-parts' were reported as ASKED FOR BUT
    # NOT BUILT *and* as BUILT BUT NOT ASKED FOR, in the same sentence -- two
    # statements that cannot both hold of one name, which is the only reason
    # the desync was visible at all. Any set difference whose names contain a
    # `-' or a `_' can be silently wrong here; this one merely happened to
    # contradict itself. C collation is byte order, which is the order comm
    # assumes, so fixing it means fixing both ends -- an LC_ALL=C comm over
    # locale-sorted input is the same bug.
    ABSENT="$(LC_ALL=C comm -23 <(requested_applets) <(enabled_applets) | tr '\n' ' ')"
    EXTRA="$(LC_ALL=C comm -13 <(requested_applets) <(enabled_applets) | tr '\n' ' ')"
    MSG="the configured tree does not build the applet set that was asked for."
    [ -n "${ABSENT# }" ] && MSG="$MSG ASKED FOR BUT NOT BUILT: ${ABSENT% } (unmet dependency; a knob spelled differently in Config.in; or CONFIG_X=y with every FEATURE_ under it off, which leaves the applet with no entry at all -- tftp is exactly that)."
    [ -n "${EXTRA# }" ] && MSG="$MSG BUILT BUT NOT ASKED FOR: ${EXTRA% } (selected as a dependency of something on the list)."
    die "$MSG (log: $CFGLOG)"
  fi
  rm -f "$CFGLOG"
fi

# `make oldconfig` resolves dependencies and will silently drop a knob whose
# deps are unmet, so asking for CONFIG_FEATURE_SH_MATH is not the same as
# getting it -- and the symptom would be a GREEN run over a stub shell.
# oldconfig resolves dependencies and drops what it cannot satisfy, so asking
# for a knob is not getting it -- and a dropped USE_BB_CRYPT comes back as an
# undefined `crypt' at LINK time, 400 objects later.
for f in $REQUIRED_ON; do
  grep -qxF "CONFIG_$f=y" "$BB/.config" \
    || { [ "$f" = USE_BB_CRYPT ] \
           && die "oldconfig dropped CONFIG_$f -- without it the link needs -lcrypt, which the gcc oracle can be given and pxx cannot (lib/crtl has no crypt), so the two sides would not be the same program"; \
         die "oldconfig dropped CONFIG_$f, which the requested applets need (see REQUIRED_ON)"; }
done
for f in $REQUIRED_VAL; do
  grep -qxF "CONFIG_$f" "$BB/.config" \
    || die "oldconfig did not keep CONFIG_$f, which the requested applets need (see REQUIRED_VAL)"
done

if printf '%s\n' $APPLETS | grep -qx ash; then
  for f in $ASH_ON; do
    grep -qxF "CONFIG_$f=y" "$BB/.config" \
      || die "oldconfig dropped CONFIG_$f -- the shell under test is not the one asked for (without FEATURE_SH_MATH, \$((arith)) is a syntax error and the whole comparison is over a stub)"
  done
  for f in $ASH_OFF; do
    grep -qxF "CONFIG_$f=y" "$BB/.config" \
      && die "CONFIG_$f is on and must not be -- it is either nondeterministic across runs or collides in the unity (see configure_tree)"
  done
fi

# The dispatch table is the POINT of rung 2, so assert which build we got rather
# than inferring it from the applet count: SINGLE_APPLET_MAIN present means the
# table was compiled out and nothing below tests it.
if [ "$NAPPLETS" -eq 1 ]; then
  grep -q "^#define SINGLE_APPLET_MAIN ${APPLETS}_main\$" "$BB/include/applet_tables.h" \
    || die "the tree's single applet is not $APPLETS"
else
  grep -q '^#define SINGLE_APPLET_MAIN' "$BB/include/applet_tables.h" \
    && die "tree still has SINGLE_APPLET_MAIN: the applet dispatch table is compiled out, so this run would test nothing it claims to"
fi

WORK="$(mktemp -d "${TMPDIR:-/tmp}/bbdiff-XXXXXX")"
# ON A FAILURE, THE LOGS SURVIVE -- because every `die' below cites a path
# INSIDE $WORK, and the same exit that prints the message used to delete it.
# Measured 2026-09-02: the 394-applet run said "see /tmp/bbdiff-KhMYud/
# oracle_sep.log" and that file was already gone, so the one diagnostic the run
# produced pointed at nothing. Not an error -- a correct-looking instruction to
# look somewhere empty, which costs a whole re-run to recover.
#
# Keeping the WHOLE dir is not the fix: they are ~530MB each (obj/ and the two
# per-target output trees are ~500MB of that) and 4.6GB of them had already
# accumulated here. So on a nonzero exit we keep the top-level *.log and *.txt
# -- every path a `die' can cite -- and drop everything else. --keep still
# keeps all of it, for when the objects are the thing you need.
cleanup() {
  st=$?
  rm -f "${CTEST:-}"
  [ -n "${BBLOCK_HELD:-}" ] && rmdir "${BBLOCK:-/nonexistent}" 2>/dev/null
  if [ "$KEEP" -eq 1 ]; then
    printf 'busybox-diff: work dir kept at %s\n' "$WORK"
  elif [ "$st" -ne 0 ] && [ -d "$WORK" ]; then
    find "$WORK" -mindepth 1 -maxdepth 1 ! -name '*.log' ! -name '*.txt' -exec rm -rf {} + 2>/dev/null
    printf 'busybox-diff: logs kept at %s (objects dropped; --keep retains them)\n' "$WORK"
  else
    rm -rf "$WORK"
  fi
}
trap cleanup EXIT

# The compiler under test is COPIED here and every build below runs the copy.
# A 265-TU run takes minutes, and `compiler/pascal26' is written IN PLACE by
# `make' -- so any other work in this tree (a rebuild, a `git stash', another
# agent's sync) swaps the binary underneath a run in flight. Nothing errors:
# the run finishes, and its own `sha256=' line then names a compiler that
# compiled only part of it. Measured 2026-09-02, on this script, by its own
# author rebuilding during a run. Pinning by PATH is not pinning.
# The snapshot lives BESIDE the original, not in $WORK: pxx derives two of its
# default crtl include roots from argv[0] (`<exe>/../lib/crtl/include' and one
# level above), and the builds below run with cwd = $BB, where the third root,
# the cwd-relative `lib/crtl/include/', does not exist. So a snapshot in /tmp
# has no crtl at all. Measured both ways from $BB: the copy beside the original
# compiles `#include <stdio.h>'; the copy in /tmp does not. From the repo root
# BOTH work, which is why this needed a control run from the cwd the harness
# actually uses rather than from the one that was convenient.
CTEST="$ROOT/compiler/.pxx-under-test-$$"
COMPILER_SRC="$COMPILER"        # what we snapshotted -- reported at :659, and
                                # under --pinned it is NOT compiler/pascal26
cp "$COMPILER" "$CTEST" || die "could not snapshot the compiler under test"
CSHA="$(sha256sum "$CTEST" | cut -d' ' -f1)"
[ -n "$CSHA" ] || die "could not hash the compiler snapshot"
COMPILER="$CTEST"

# ---- the unity, generated from the link map ---------------------------------
# The map names archive MEMBERS (`foo.o`); the include list needs their SOURCES.
# crtbegin/crtend are the toolchain's, not busybox's, and appletlib is emitted
# by the preamble because its position is load-bearing (see busybox_cat_unity.c).
UNITY="$WORK/busybox_unity.c"
MAP="$BB/busybox_unstripped.map"
[ -f "$MAP" ] || die "no $MAP -- the tree built no map, so the member list cannot be read"

# The version the tree would compile in, so the unity is not built with a
# version string from a different release than the source it includes. It lives
# in the top-level Makefile (Makefile.flags builds -DBB_VER from it); there is
# no header to read it out of, and a previous cut of this script looked for one
# that has never existed -- so BB_VER silently fell back to the hardcoded tag
# for the whole of rung 1. Harmless there (nothing `cat` prints contains it) and
# still worth reading from the one place that has it.
bbver_field() { sed -n "s/^$1 *= *//p" "$BB/Makefile" | head -1 | tr -d ' \t'; }
BBVER="$(bbver_field VERSION).$(bbver_field PATCHLEVEL).$(bbver_field SUBLEVEL)$(bbver_field EXTRAVERSION)"
case "$BBVER" in
  [0-9]*.[0-9]*.[0-9]*) ;;
  *) die "could not read a version out of $BB/Makefile (got '$BBVER')" ;;
esac

# Preamble: everything in busybox_cat_unity.c up to and including the
# appletlib.c include. One copy of those facts, in the file that documents them.
sed -n '1,/^#include "libbb\/appletlib.c"$/p' "$CATUNITY" > "$UNITY"
grep -q '^#include "libbb/appletlib.c"$' "$UNITY" \
  || die "$CATUNITY no longer ends its preamble with the appletlib.c include"

gen_includes() {   # archive members -> #include lines, appletlib/crt* removed
  # THE MEMBER'S DIRECTORY IS PART OF ITS IDENTITY. The map names members as
  # `libbb/lib.a(uuencode.o)', and an earlier cut of this took the BASENAME and
  # went looking for `uuencode.c' with find. Six basenames exist twice in this
  # tree (common.c login.c printenv.c ssl_helper.c time.c uuencode.c), so the
  # sort|head -1 picked `coreutils/uuencode.c' deterministically, dropped
  # `libbb/uuencode.c' entirely, and the dedupe by basename hid that two
  # members had collapsed into one. It failed the only way this class fails:
  # silently, and then as `undefined reference to bb_uuencode' at link time,
  # in GCC's OWN build -- a name standing in for the thing it names.
  #
  # SECOND INSTANCE OF THE SAME CLASS, measured 2026-09-02: the member pattern
  # was `[a-z_0-9]+\.o', which does not match a HYPHEN. busybox has exactly two
  # such objects -- `loginutils/lib.a(add-remove-shell.o)' and
  # `networking/lib.a(ether-wake.o)' -- so both were dropped from the TU list,
  # silently, and the 394-applet run died as `undefined reference to
  # add_remove_shell_main' in the GCC ORACLE's link. No busybox source with a
  # hyphen was in any earlier applet set, which is the only reason this survived
  # 141- and 265-applet runs. The directory part of the pattern already allowed
  # `-' (console-tools/ needs it); only the member part did not.
  local mem src n
  grep -oE '[a-zA-Z0-9_/.+-]+\.a\([A-Za-z0-9_.+-]+\.o\)' "$MAP" | sort -u \
    | sed 's|/lib\.a(|/|; s|\.o)$|.c|' \
    | grep -vE '/(crtbegin|crtend|crti|crtn|appletlib)\.c$' \
    | while read -r src; do
        [ -f "$BB/$src" ] || { printf 'archive member maps to %s, which is not a file\n' "$src" >&2; return 1; }
        printf '#include "%s"\n' "$src"
      done
}

gen_includes > "$WORK/includes.txt.raw" || die "could not map every archive member to a source file"
[ -s "$WORK/includes.txt.raw" ] || die "the map yielded no archive members -- refusing to build an empty unity"
# The list must ACCOUNT FOR every archive member the tree's own link used. A
# generator that silently merges two members produces a shorter list and a
# build that is missing a translation unit, which shows up much later as an
# undefined reference blaming an applet that did nothing wrong.
nmem=$(grep -oE '[a-zA-Z0-9_/.+-]+\.a\([A-Za-z0-9_.+-]+\.o\)' "$MAP" | sort -u \
       | sed 's|/lib\.a(|/|; s|\.o)$|.c|' \
       | grep -vcE '/(crtbegin|crtend|crti|crtn|appletlib)\.c$')
ninc=$(wc -l < "$WORK/includes.txt.raw")
[ "$nmem" -eq "$ninc" ] || die "the map has $nmem archive members but the include list has $ninc entries -- some member was dropped or merged, and the build below would be missing a translation unit"

# AND THE GUARD ABOVE CANNOT SEE A MEMBER THE PATTERN NEVER MATCHED, because
# both of its sides are built from that same pattern. That is how the hyphen
# case got through: nmem and ninc agreed exactly, both wrong by the same two.
# So count the members again with a pattern that FAILS DIFFERENTLY -- anything
# at all inside `.a(...)' -- and require the two to agree. This one is about
# the pattern; the one above is about the mapping.
nany=$(grep -oE '\.a\([^)]*\.o\)' "$MAP" | sort -u | wc -l)
nmatched=$(grep -oE '\.a\([A-Za-z0-9_.+-]+\.o\)' "$MAP" | sort -u | wc -l)
[ "$nany" -eq "$nmatched" ] || die "the map names $nany archive members but the member pattern matches only $nmatched -- these are unreadable to it: $(grep -oE '\.a\([^)]*\.o\)' "$MAP" | sort -u | grep -vE '\.a\([A-Za-z0-9_.+-]+\.o\)$' | tr '\n' ' ')"

# SECOND ORDERING CONSTRAINT, and it is the mirror of appletlib.c's "must come
# FIRST": shell/*.c must come LAST.
#
# shell/ash.c reaches its globals through 40 #defines of very ordinary names --
# `#define optlist (G_misc.optlist)`, and then `#define eflag optlist[0]`. Those
# are TU-local in a real link and leak forward in a unity. Measured with gcc,
# which is the whole reason this is here rather than being my theory:
#
#   ./shell/ash.c:503:21: error: expected identifier before '(' token
#     503 | #define optlist     (G_misc.optlist    )
#   ./shell/ash.c:428:15: note: in expansion of macro 'optlist'
#     428 | #define eflag optlist[0]
#   ./coreutils/echo.c:93:17: note: in expansion of macro 'eflag'
#      93 |     eflag = 0,  /* 0 -- disable escape sequences */
#
# echo.c's own local variable `eflag` became `G_misc.optlist[0]`. Moving the
# shell to the end builds clean under gcc with zero diagnostics. Note what this
# is NOT: not a pxx defect, not a busybox defect. It is the unity build model
# reaching its ceiling on a file that assumes it owns its namespace -- so it is
# EVIDENCE FOR separate compilation, not a workaround that removes the need.
# The next such file (hush.c) cannot be ordered around this one.
grep -v '^#include "shell/'  "$WORK/includes.txt.raw" >  "$WORK/includes.txt"
grep    '^#include "shell/'  "$WORK/includes.txt.raw" >> "$WORK/includes.txt" || true
cat "$WORK/includes.txt" >> "$UNITY"

# The ordering above is load-bearing and silent when wrong (it fails as a
# confusing error inside an unrelated applet), so assert the artifact has it.
if grep -q '^#include "shell/' "$WORK/includes.txt"; then
  tail -1 "$WORK/includes.txt" | grep -q '^#include "shell/' \
    || die "a shell TU is not last in the generated unity -- ash's macros will leak into whatever follows"
  # No ordering saves this pair (see the ASH_TEST note in configure_tree), so
  # catch it here with its cause rather than as 200 lines of gcc errors blaming
  # a macro expansion three files away.
  #
  # UNITY MODE ONLY. The message has always ended "separate compilation is the
  # fix", and once that mode existed the guard was still refusing the exact
  # combination the fix makes legal -- a true statement about the unity, obeyed
  # by tooling in a mode it was not about. Under --separate each file is its own
  # translation unit and neither can reach the other's macros.
  if [ "$SEPARATE" -eq 0 ] && grep -q '^#include "coreutils/test.c"$' "$WORK/includes.txt"; then
    die "coreutils/test.c and shell/ash.c both claim ordinary identifiers via globals macros and collide in BOTH include orders -- this unity cannot contain both. Separate compilation is the fix (--separate); turning ASH_TEST back on is not."
  fi
fi

# POSITIVE CONTROL: for the cat-only configuration the generated list must be
# exactly rung 1's. Anything else means the generator drifted from the file the
# byte-identical claim was measured over, and the run stops.
if [ "$APPLETS" = "cat" ]; then
  sed -n '/^#include "libbb\/appletlib.c"$/,$p' "$CATUNITY" | sed 1d | sort > "$WORK/control_want.txt"
  sort "$WORK/includes.txt" > "$WORK/control_got.txt"
  if ! cmp -s "$WORK/control_want.txt" "$WORK/control_got.txt"; then
    printf '  FAIL    generated include list differs from %s\n' "$CATUNITY"
    diff "$WORK/control_want.txt" "$WORK/control_got.txt"
    die "the generator does not reproduce rung 1's translation unit"
  fi
  printf '  CONTROL generated include list == %s (%d members)\n' \
         "$(basename "$CATUNITY")" "$(wc -l < "$WORK/includes.txt")"
fi

INC="-I. -Iinclude -Ilibbb"
NTU=$(( $(wc -l < "$WORK/includes.txt") + 1 ))

# How many CASES a comparison covered -- the number the PASS line reports, so it
# has to be right. Two things make the obvious spelling wrong, and both were
# measured here rather than reasoned about:
#   * `-a`, because one case cats 4KB of /dev/urandom. Without it grep decides
#     the transcript is binary, prints "binary file matches" instead of the
#     lines, and the count is 0 -- which printed `PASS ... over 0 cases`.
#   * exclude `### exit=`, because each case prints one, and one of THOSE does
#     not start a line at all: cat'ing nonl.txt leaves the cursor mid-line, so
#     that marker is glued to the file's last bytes. Counting every `^### `
#     reported 23 for 12 cases.
count_cases() { grep -a '^### ' "$1" | grep -avc '^### exit='; }

printf 'busybox-diff: tree=%s (busybox %s)\n' "$BB" "$BBVER"
# THE PROVENANCE MUST NAME THE BINARY THAT WAS ACTUALLY SNAPSHOTTED. This line
# used to end in a FIXED `(snapshot of $ROOT/compiler/pascal26)', so a --pinned
# run announced itself as an unpinned one -- one true field (the sha on the next
# line) beside one false one, which is the shape that survives review because
# the reader has no reason to distrust either. Found 2026-09-04 by franks-ab,
# whose pinned run printed c31d03b2 while its compiler/pascal26 was e1584248.
printf 'busybox-diff: compiler=%s (snapshot of %s)\n' "$COMPILER" "$COMPILER_SRC"
printf 'busybox-diff: sha256=%s\n' "$CSHA"
printf 'busybox-diff: applets=%s  translation units=%d\n' "$APPLETS" "$NTU"

# ---- the fixed input set ----------------------------------------------------
D="$WORK/data"; mkdir -p "$D"
: > "$D/empty.txt"
printf 'alpha\nbeta\ngamma\n'            > "$D/a.txt"
printf 'one\ntwo\n'                      > "$D/b.txt"
printf 'no trailing newline'             > "$D/nonl.txt"
head -c 4096 /dev/urandom                > "$D/bin.dat"
# missing.txt deliberately does not exist

# A binary is INSTALLED into its own directory as `busybox` plus one symlink per
# applet, because argv[0] is what a multi-applet build dispatches on. For a
# single-applet build the layout is harmless and the direct invocation below is
# byte-for-byte rung 1's.
install_bin() {   # $1 = dir, $2 = binary
  local a
  mkdir -p "$1"
  cp "$2" "$1/busybox"
  # `busybox' is skipped: it is already there as the REAL binary, and
  # `ln -sf busybox $1/busybox' replaces it with a symlink to itself. Every
  # other applet then resolves through that loop, so the whole run dies with
  # "Too many levels of symbolic links" on every case -- 595 of them, measured
  # 2026-09-02, the first time an applet list contained the multiplexer's own
  # name. The self-link is the one input this loop cannot be given.
  for a in $APPLETS; do
    [ "$a" = busybox ] && continue
    ln -sf busybox "$1/$a"
  done
  # Positive control: the thing every symlink points at has to be the binary.
  # A test for "the symlinks exist" passes on the broken layout.
  [ -f "$1/busybox" ] && [ ! -L "$1/busybox" ] && [ -x "$1/busybox" ] \
    || die "install_bin left $1/busybox as something other than the real executable"
}

run_one() {   # $1 = runner ("" native), $2 = argv[0] path, rest = args
  local runner="$1" bin="$2"; shift 2
  if [ -n "$runner" ]; then printf 'piped-stdin\n' | $runner "$bin" "$@"
  else                      printf 'piped-stdin\n' | "$bin" "$@"; fi
}

# Rung 1's case list, unchanged and in its original order, so a single-applet
# run reproduces the resolved ticket's measurement rather than something near it.
run_cat_cases() {   # $1 = runner, $2 = the path to invoke cat through
  local runner="$1" bin="$2" args
  for args in "$D/empty.txt" "$D/a.txt" "$D/bin.dat" "$D/a.txt $D/b.txt" \
              "$D/nonl.txt $D/a.txt" "$D/a.txt - $D/b.txt" "-" "$D/missing.txt" \
              "$D/a.txt $D/missing.txt $D/b.txt" "-u $D/a.txt" \
              "$D/a.txt $D/a.txt $D/a.txt"; do
    printf '### [%s]\n' "$args"
    run_one "$runner" "$bin" $args
    printf '### exit=%d\n' "$?"
  done
  printf '### no-args (stdin)\n'
  if [ -n "$runner" ]; then printf 'x\ny\n' | $runner "$bin"
  else                      printf 'x\ny\n' | "$bin"; fi
  printf '### exit=%d\n' "$?"
}

# Everything a single applet cannot reach: the dispatch table, both ways in.
run_dispatch_cases() {   # $1 = runner, $2 = install dir
  local runner="$1" dir="$2" a
  for a in $APPLETS; do
    printf '### argv0 [%s]\n' "$a"
    run_one "$runner" "$dir/$a" --help
    printf '### exit=%d\n' "$?"
    printf '### busybox-arg [%s]\n' "$a"
    run_one "$runner" "$dir/busybox" "$a" --help
    printf '### exit=%d\n' "$?"
  done
  printf '### --list\n';        run_one "$runner" "$dir/busybox" --list;        printf '### exit=%d\n' "$?"
  printf '### --help\n';        run_one "$runner" "$dir/busybox" --help;        printf '### exit=%d\n' "$?"
  printf '### no-such-applet\n'; run_one "$runner" "$dir/busybox" nosuchapplet;  printf '### exit=%d\n' "$?"
  printf '### bare busybox\n';  run_one "$runner" "$dir/busybox";               printf '### exit=%d\n' "$?"
}

run_echo_cases() {   # $1 = runner, $2 = install dir
  local runner="$1" dir="$2" args
  for args in "hello world" "-n no-newline" "-e a\tb" "-e esc\\\\n" "" "-" "--" \
              "-n -e x\ty"; do
    printf '### echo [%s]\n' "$args"
    run_one "$runner" "$dir/echo" $args
    printf '### exit=%d\n' "$?"
  done
}

has_applet() { case " $APPLETS " in *" $1 "*) return 0 ;; *) return 1 ;; esac; }

# ---- ash ---------------------------------------------------------------------
# Rung 2's second bar. Two constraints shape every case below, and both are
# about what a SHELL drags in that cat and echo do not:
#
# 1. BUILTINS ONLY -- no `sort`, `tr`, `wc`, `ls`, not even `cat`. Under
#    tools/run_target.sh the shell itself runs on qemu-user, so any command it
#    execs is a NATIVE binary being started by an emulated process. Those rows
#    would fail for reasons that have nothing to do with codegen, which is the
#    worst kind of red. Forks (subshells, pipelines, command substitution) are
#    fine and are exercised deliberately; it is exec of a foreign binary that is
#    out. This is also why FEATURE_SH_STANDALONE stays off -- it would turn some
#    of these into in-process applet calls and quietly change what is tested.
# 2. NOTHING THAT CARRIES THE ENVIRONMENT. $$ $PPID $RANDOM $SECONDS, dates,
#    `jobs`, and $0 (the install dir differs between oracle and subject) all
#    differ between two builds of the SAME program, so they would diff as
#    failures. ASH_RANDOM_SUPPORT and ASH_JOB_CONTROL are off for this reason.
#
# Each script takes a scratch dir as $1 and prints its own `### ` markers, so a
# divergence names the case rather than just the group.
write_ash_scripts() {   # $1 = dir
  local d="$1"
  mkdir -p "$d"

  cat > "$d/01_arith.sh" <<'ASH'
echo "### ash arith"
echo $((3+4*2)) $((7/2)) $((7%2)) $((1<<10)) $((-3*-3))
x=5; echo $((x+1)) $((x*x)) $((x>3)) $((x==5)) $((x!=5))
echo $((0x10)) $((010)) $(( (1+2)*3 )) $(( 7&3 )) $(( 7|8 )) $(( 7^3 ))
echo $(( 1 && 0 )) $(( 1 || 0 )) $(( !0 )) $(( ~0 ))
echo "### ash arith 64-bit"
echo $(( 1 << 40 )) $(( 2147483647 + 1 )) $(( -9223372036854775807 - 1 ))
ASH

  cat > "$d/02_param.sh" <<'ASH'
echo "### ash parameter expansion"
x=abcdef
echo ${#x} ${x#a} ${x%f} ${x##*c} ${x%%c*}
unset u; y=set
echo ${u:-def} ${u:+no} ${y:+yes} ${u-D} ${y-E}
echo "### ash bash-compat substring"
echo ${x:2:3} ${x:0:1} ${x:4}
echo "### ash positional"
set -- a b c
echo $# $1 $3 "$@" "$*"
set -- a b c d; shift 2; echo $#-$1-$2
echo "### ash quoting"
echo 'a  b' "c  d" e\ \ f "it's" '$notexpanded'
v=w; echo "$v${v}x" '${v}'
ASH

  cat > "$d/03_control.sh" <<'ASH'
echo "### ash for/while/until"
for i in 1 2 3; do printf %s $i; done; echo
i=0; while case $((i<4)) in 1) true;; *) false;; esac; do i=$((i+1)); printf %s $i; done; echo
i=0; until case $((i>=3)) in 1) true;; *) false;; esac; do i=$((i+1)); done; echo $i
for i in 1 2 3 4 5; do case $i in 3) continue;; esac; printf %s $i; done; echo
for i in 1 2 3 4 5; do case $i in 4) break;; esac; printf %s $i; done; echo
echo "### ash case"
for w in aa bb cc dd; do case $w in aa) printf A;; bb|cc) printf B;; *) printf Z;; esac; done; echo
for w in abc a.c xyz; do case $w in a?c) printf Q;; a*) printf S;; *) printf N;; esac; done; echo
echo "### ash and/or/status"
true && echo yes; false || echo no; false && echo bad; echo $?
(exit 42); echo $?
if case $((1<2)) in 1) true;; *) false;; esac; then echo lt; else echo none; fi
echo "### ash arithmetic conditions"
x=7; case $((x%2)) in 1) echo odd;; 0) echo even;; esac
echo $((3>2)) $((3<2)) $((3>=3)) $((2!=2))
ASH

  cat > "$d/04_func.sh" <<'ASH'
echo "### ash functions"
f() { echo "f($1,$2)"; return 3; }
f x y; echo $?
g() { local v=in; echo $v; }
v=out; g; echo $v
rec() { case $(($1<=0)) in 1) return;; esac; printf %s $1; rec $(( $1 - 1 )); }
rec 5; echo
echo "### ash command substitution"
echo "[$(echo nested $(echo deep))]"
echo "[`echo old`]"
n=$(printf 'a\nb\n'); echo "[$n]"
echo "### ash subshell vs group"
v=1; (v=2); echo $v; { v=3; }; echo $v
echo "### ash eval"
w=world; eval 'echo hello $w'
echo "### ash command -v"
command -v echo; command -v printf
ASH

  cat > "$d/05_redir.sh" <<'ASH'
echo "### ash redirection"
d=$1
echo hi > "$d/r1"; echo bye >> "$d/r1"
while read l; do printf '<%s>' "$l"; done < "$d/r1"; echo
echo "### ash heredoc"
while read l; do printf '[%s]' "$l"; done <<EOF
line $((1+1))
$w plain
EOF
echo
while read l; do printf '[%s]' "$l"; done <<'EOF'
no $expansion here
EOF
echo
echo "### ash read from pipe"
printf 'l1\nl2\n' | { read a; read b; echo "$b/$a"; }
echo "### ash glob"
: > "$d/g1"; : > "$d/g2"; : > "$d/h3"
( cd "$d" && echo g* h* z* )
echo "### ash printf builtin"
printf '%s|%d|%x|%o|%c\n' str 42 255 8 A
printf '%5s|%-5s|%05d\n' r l 42
ASH

  cat > "$d/06_misc.sh" <<'ASH'
echo "### ash IFS and word splitting"
old=$IFS; IFS=:; set -- $(echo a:b:c); echo $#-$1-$3; IFS=$old
echo "### ash trap EXIT"
( trap 'echo trapped' EXIT; echo body )
echo "### ash set -e"
( set -e; false; echo NOTREACHED ); echo $?
echo "### ash set -u"
( set -u; echo ${nope} ) 2>/dev/null; echo $?
echo "### ash getopts"
set -- -a -b val rest
while getopts ab: o 2>/dev/null; do echo "opt=$o arg=$OPTARG"; done
shift $((OPTIND-1)); echo "rest=$1"
echo "### ash exit code propagation"
f() { return 7; }; f || echo "got $?"
ASH
}

run_ash_cases() {   # $1 = runner, $2 = install dir
  local runner="$1" dir="$2" f
  write_ash_scripts "$dir/ashsrc"
  rm -rf "$dir/ashtmp"; mkdir -p "$dir/ashtmp"
  for f in "$dir/ashsrc"/*.sh; do
    printf '### ash script [%s]\n' "$(basename "$f")"
    run_one "$runner" "$dir/ash" "$f" "$dir/ashtmp"
    printf '### exit=%d\n' "$?"
  done
}


# The coreutils half of a userland. Same two constraints as the ash cases and
# for the same reasons, plus one more that is specific to file tools:
#
#   EVERYTHING RUNS UNDER $D, WHICH IS SHARED. The oracle and each subject are
#   installed in DIFFERENT directories ($WORK/g vs $WORK/p_<target>), so any
#   path a tool prints from its own install dir would diff on every row for a
#   reason that is not a defect. $D is one directory used by both, so an error
#   message naming a path is comparable -- and error messages are half of what
#   is being compared here, since that is where errno reaches the output.
#
#   NOTHING THAT CARRIES A TIMESTAMP, a uid, or a device number: no `cp -a`,
#   no `-p`, no mtime-sensitive flag. Two builds of the same program disagree
#   on none of those, but two RUNS do.
#
# The scratch tree is rebuilt per run, so a row never sees the previous run's
# leftovers and the cases can be read in any order.
run_coreutils_cases() {   # $1 = runner, $2 = install dir
  local runner="$1" dir="$2" c="$D/cu"
  rm -rf "$c"; mkdir -p "$c"
  printf 'alpha\nbeta\ngamma\n' > "$c/three.txt"
  printf 'no-trailing-newline' > "$c/nonl.txt"

  if has_applet pwd; then
    printf '### pwd\n'
    ( cd "$c" && run_one "$runner" "$dir/pwd" ); printf '### exit=%d\n' "$?"
  fi
  if has_applet mkdir; then
    for a in "$c/d1" "-p $c/d2/d3/d4" "$c/d1" "-p $c/d1" "$c/nope/deep"; do
      printf '### mkdir [%s]\n' "$a"; run_one "$runner" "$dir/mkdir" $a; printf '### exit=%d\n' "$?"
    done
  fi
  if has_applet wc; then
    for a in "$c/three.txt" "-l $c/three.txt" "-w $c/three.txt" "-c $c/three.txt" \
             "$c/three.txt $c/nonl.txt" "$c/missing.txt"; do
      printf '### wc [%s]\n' "$a"; run_one "$runner" "$dir/wc" $a; printf '### exit=%d\n' "$?"
    done
  fi
  if has_applet head; then
    for a in "$c/three.txt" "-n 2 $c/three.txt" "-n 0 $c/three.txt" "-n 99 $c/three.txt" \
             "$c/missing.txt"; do
      printf '### head [%s]\n' "$a"; run_one "$runner" "$dir/head" $a; printf '### exit=%d\n' "$?"
    done
  fi
  if has_applet cp; then
    printf '### cp file\n';    run_one "$runner" "$dir/cp" "$c/three.txt" "$c/copy.txt"; printf '### exit=%d\n' "$?"
    printf '### cp missing\n'; run_one "$runner" "$dir/cp" "$c/missing.txt" "$c/x.txt";  printf '### exit=%d\n' "$?"
    printf '### cp -r\n';      run_one "$runner" "$dir/cp" -r "$c/d2" "$c/d2copy";       printf '### exit=%d\n' "$?"
  fi
  if has_applet mv; then
    printf '### mv file\n';    run_one "$runner" "$dir/mv" "$c/copy.txt" "$c/moved.txt"; printf '### exit=%d\n' "$?"
    printf '### mv missing\n'; run_one "$runner" "$dir/mv" "$c/missing.txt" "$c/y.txt";  printf '### exit=%d\n' "$?"
  fi
  if has_applet printf; then
    for a in '%s|%d|%x\n str 42 255' '%5s|%-5s|%05d\n r l 42' '%c%c\n A B' 'plain\n'; do
      printf '### printf [%s]\n' "$a"; run_one "$runner" "$dir/printf" $a; printf '### exit=%d\n' "$?"
    done
  fi
  if has_applet rm; then
    printf '### rm file\n';    run_one "$runner" "$dir/rm" "$c/moved.txt";     printf '### exit=%d\n' "$?"
    printf '### rm missing\n'; run_one "$runner" "$dir/rm" "$c/missing.txt";   printf '### exit=%d\n' "$?"
    printf '### rm -f\n';      run_one "$runner" "$dir/rm" -f "$c/missing.txt"; printf '### exit=%d\n' "$?"
    printf '### rm dir\n';     run_one "$runner" "$dir/rm" "$c/d1";            printf '### exit=%d\n' "$?"
    printf '### rm -rf\n';     run_one "$runner" "$dir/rm" -rf "$c/d2";        printf '### exit=%d\n' "$?"
  fi
  if has_applet sleep; then
    printf '### sleep 0\n';   run_one "$runner" "$dir/sleep" 0;    printf '### exit=%d\n' "$?"
    printf '### sleep bad\n'; run_one "$runner" "$dir/sleep" zzz;  printf '### exit=%d\n' "$?"
  fi
  if has_applet sort; then
    printf 'delta\nalpha\ncharlie\nbravo\nalpha\n' > "$c/uns.txt"
    printf '10\n9\n100\n1\n' > "$c/nums.txt"
    for a in "$c/uns.txt" "-r $c/uns.txt" "-u $c/uns.txt" "-n $c/nums.txt" "$c/missing.txt"; do
      printf '### sort [%s]\n' "$a"; run_one "$runner" "$dir/sort" $a; printf '### exit=%d\n' "$?"
    done
  fi
  if has_applet touch; then
    # Timestamps are never PRINTED here -- the resulting-tree row is what shows
    # the file was created, so this stays deterministic across two runs.
    printf '### touch new\n';     run_one "$runner" "$dir/touch" "$c/touched"; printf '### exit=%d\n' "$?"
    printf '### touch existing\n';run_one "$runner" "$dir/touch" "$c/three.txt"; printf '### exit=%d\n' "$?"
    printf '### touch nodir\n';   run_one "$runner" "$dir/touch" "$c/nope/x"; printf '### exit=%d\n' "$?"
  fi
  if has_applet chmod; then
    printf '### chmod ok\n';      run_one "$runner" "$dir/chmod" 0644 "$c/three.txt"; printf '### exit=%d\n' "$?"
    printf '### chmod symbolic\n';run_one "$runner" "$dir/chmod" a-w "$c/three.txt"; printf '### exit=%d\n' "$?"
    printf '### chmod missing\n'; run_one "$runner" "$dir/chmod" 0644 "$c/missing.txt"; printf '### exit=%d\n' "$?"
    run_one "$runner" "$dir/chmod" 0644 "$c/three.txt" >/dev/null 2>&1   # leave it writable for rm
  fi
  if has_applet ln; then
    printf '### ln -s\n';       run_one "$runner" "$dir/ln" -s three.txt "$c/link1"; printf '### exit=%d\n' "$?"
    printf '### ln hard\n';     run_one "$runner" "$dir/ln" "$c/three.txt" "$c/link2"; printf '### exit=%d\n' "$?"
    printf '### ln exists\n';   run_one "$runner" "$dir/ln" -s three.txt "$c/link1"; printf '### exit=%d\n' "$?"
    printf '### ln missing\n';  run_one "$runner" "$dir/ln" "$c/missing.txt" "$c/link3"; printf '### exit=%d\n' "$?"
  fi
  # The tree that is LEFT is part of the comparison: it catches a tool that
  # reported success and did nothing, which every row above would miss.
  printf '### resulting tree\n'
  ( cd "$c" && find . | sort )
  printf '### exit=%d\n' "$?"
}

# ---- REAL ARGUMENTS, because `--help' is not a program ------------------------
# 516 of the 621 cases at 258 applets were `applet --help', twice per applet
# (run_dispatch_cases). That group is worth having -- it proves the dispatch
# table both ways in -- but it exercises the usage-string path and almost
# nothing else. Measured 2026-09-04 by franks-ab: booting the same binary with
# REAL arguments found a silent miscompile inside a minute. `uname -a' printed
# `Linux' eight times, because busybox reads struct utsname through
# `static const unsigned short utsname_offset[] = { offsetof(...) }' and
# offsetof in a static ARRAY initializer folded to 0, zeroing the declaration
# (bug-c-offsetof-in-a-static-array-initializer-folds-to-zero-silently, p75).
# Every --help case passed throughout. So this group exists to make the
# transcript do WORK, and `uname' is its first row on purpose.
#
# THE ONLY RULE HERE IS DETERMINISM BETWEEN THE TWO RUNS. The gcc build and the
# pxx build execute minutes apart on the same host, so anything reading the
# clock, a pid, or a file's mtime differs for reasons that are not codegen and
# reds the whole transcript. Deliberately excluded, and each for a measured
# reason rather than caution: `date' and `uptime' (clock), `ps' `top' `free'
# `df' (live system state), `ls -l' and `stat' (mtimes -- the fixture dir is
# recreated per run, so its timestamps are NOT equal between them), and any
# compressor without a flag that suppresses the stored name and mtime.
# ONE MORE RULE, AND IT IS NOT OBVIOUS: NOTHING HERE MAY PRINT ITS OWN argv[0].
# The three builds live in different install dirs ($WORK/g, $WORK/u,
# $WORK/p_<target>), so a usage error that quotes the binary path differs
# between them and reds the transcript for a reason that is not codegen.
# Measured while adding this group: `od -An -tx1' is not supported by this
# config and answered
#     .../bbdiff-clAqNV/g/od: invalid option -- 'A'
#     .../bbdiff-clAqNV/u/od: invalid option -- 'A'
# -- two correct messages about two different paths, which the harness reported
# as "the two ORACLES disagree", both of them being gcc builds of one source.
# The guard was right and the case was wrong. So every row below runs with
# cwd = $dir and argv[0] = ./applet, which is identical in all three, while
# FIXTURE paths stay absolute because those ARE equal across builds.
ra_one() {   # $1 = runner, $2 = install dir, $3 = applet, rest = args
  local runner="$1" dir="$2" ap="$3"; shift 3
  ( cd "$dir" && run_one "$runner" "./$ap" "$@" )
}
run_realargs_cases() {   # $1 = runner, $2 = install dir
  local runner="$1" dir="$2" c="$D/ra" a
  rm -rf "$c"; mkdir -p "$c"
  printf 'gamma\nalpha\nbeta\nalpha\n'            > "$c/words"
  printf 'a\tb\tc\n1\t2\t3\n'                    > "$c/tabs"
  printf 'The quick brown fox\njumps over 42 dogs\n' > "$c/prose"
  printf '\000\001\002\377binary\n'               > "$c/bin"
  printf 'I: Bus=0011\nH: Handlers=kbd event1\n\nI: Bus=0011\nH: Handlers=mouse0 event4\n' > "$c/devices"

  # uname: the row that caught the offsetof miscompile. -a is the one that
  # walks the whole offset table; the singles pin down WHICH field is wrong
  # when it breaks, so the transcript localises rather than just reddening.
  if has_applet uname; then
    for a in "-a" "-s" "-n" "-r" "-v" "-m" "-p" "-i" "-o" "-snrvm" ""; do
      printf '### uname [%s]\n' "$a"; ra_one "$runner" "$dir" uname $a; printf '### exit=%d\n' "$?"
    done
  fi
  # Hashes and checksums: a wrong byte anywhere in the buffer changes the digest,
  # so these fail on corruption that a line-oriented tool would print past.
  # The digest is of a FIXTURE path, which is equal across builds; the filename
  # each prints is that same absolute path, so the rows stay comparable.
  for a in md5sum sha1sum sha256sum sha512sum cksum; do
    has_applet "$a" || continue
    printf '### %s [words]\n' "$a"; ra_one "$runner" "$dir" "$a" "$c/words"; printf '### exit=%d\n' "$?"
    printf '### %s [bin]\n'   "$a"; ra_one "$runner" "$dir" "$a" "$c/bin";   printf '### exit=%d\n' "$?"
  done
  # Encoders: byte-exact, and base64 round-trips, so the decode row is a control
  # on the encode row rather than a second independent guess.
  if has_applet base64; then
    printf '### base64\n';    ra_one "$runner" "$dir" base64 "$c/bin"; printf '### exit=%d\n' "$?"
    ra_one "$runner" "$dir" base64 "$c/bin" > "$c/b64" 2>/dev/null
    printf '### base64 -d\n'; ra_one "$runner" "$dir" base64 -d "$c/b64"; printf '### exit=%d\n' "$?"
  fi
  has_applet base32  && { printf '### base32\n';  ra_one "$runner" "$dir" base32 "$c/bin";   printf '### exit=%d\n' "$?"; }
  has_applet xxd     && { printf '### xxd\n';     ra_one "$runner" "$dir" xxd "$c/bin";      printf '### exit=%d\n' "$?"; }
  has_applet od      && { printf '### od\n';      ra_one "$runner" "$dir" od "$c/bin";       printf '### exit=%d\n' "$?"; }
  has_applet hexdump && { printf '### hexdump\n'; ra_one "$runner" "$dir" hexdump "$c/bin";  printf '### exit=%d\n' "$?"; }
  # Text transforms, each with an ordering or a boundary in it.
  has_applet sort   && { printf '### sort\n';        ra_one "$runner" "$dir" sort "$c/words";        printf '### exit=%d\n' "$?"; }
  has_applet sort   && { printf '### sort -u -r\n';  ra_one "$runner" "$dir" sort -u -r "$c/words";  printf '### exit=%d\n' "$?"; }
  has_applet uniq   && { printf '### uniq -c\n';     ra_one "$runner" "$dir" uniq -c "$c/words";     printf '### exit=%d\n' "$?"; }
  has_applet tac    && { printf '### tac\n';         ra_one "$runner" "$dir" tac "$c/words";         printf '### exit=%d\n' "$?"; }
  has_applet rev    && { printf '### rev\n';         ra_one "$runner" "$dir" rev "$c/words";         printf '### exit=%d\n' "$?"; }
  has_applet nl     && { printf '### nl\n';          ra_one "$runner" "$dir" nl "$c/words";          printf '### exit=%d\n' "$?"; }
  has_applet cut    && { printf '### cut -f2\n';     ra_one "$runner" "$dir" cut -f2 "$c/tabs";      printf '### exit=%d\n' "$?"; }
  has_applet expand && { printf '### expand\n';      ra_one "$runner" "$dir" expand "$c/tabs";       printf '### exit=%d\n' "$?"; }
  has_applet fold   && { printf '### fold -w 8\n';   ra_one "$runner" "$dir" fold -w 8 "$c/prose";   printf '### exit=%d\n' "$?"; }
  has_applet sed    && { printf '### sed\n';         ra_one "$runner" "$dir" sed -e 's/[0-9][0-9]*/N/g' "$c/prose"; printf '### exit=%d\n' "$?"; }
  has_applet grep   && { printf '### grep -c\n';     ra_one "$runner" "$dir" grep -c alpha "$c/words"; printf '### exit=%d\n' "$?"; }
  has_applet grep   && { printf '### grep -E\n';     ra_one "$runner" "$dir" grep -E '^(alpha|beta)$' "$c/words"; printf '### exit=%d\n' "$?"; }
  has_applet awk    && { printf '### awk\n';         ra_one "$runner" "$dir" awk '{ n += NF } END { print NR, n }' "$c/prose"; printf '### exit=%d\n' "$?"; }
  # A loop whose body is an `if` that is false on some pass, with an `exit`
  # inside: an older pxx built an awk that SPUN here forever (the Nodisx mouse
  # probe stalled init). timeout turns a hang into exit 124, not a stuck run.
  has_applet awk    && { printf '### awk loop-if-exit\n'; ( cd "$dir" && printf 'piped-stdin\n' | timeout 60 $runner ./awk '/^H:/ && /mouse/ { for (i = 1; i <= NF; i++) if ($i ~ /^event/) { print "/dev/input/" $i; exit } }' "$c/devices" ); printf '### exit=%d\n' "$?"; }
  has_applet awk    && { printf '### awk for-if-never\n'; ( cd "$dir" && printf 'piped-stdin\n' | timeout 60 $runner ./awk 'BEGIN { for (i = 1; i <= 3; i++) if (i == 9) exit; print "after", i }' ); printf '### exit=%d\n' "$?"; }
  # Arithmetic and string edges -- integer width, overflow and sign live here.
  has_applet seq    && { printf '### seq\n';         ra_one "$runner" "$dir" seq 1 2 9;              printf '### exit=%d\n' "$?"; }
  has_applet factor && { printf '### factor\n';      ra_one "$runner" "$dir" factor 4294967297;      printf '### exit=%d\n' "$?"; }
  has_applet expr   && { printf '### expr\n';        ra_one "$runner" "$dir" expr 2147483647 + 1;    printf '### exit=%d\n' "$?"; }
  has_applet basename && { printf '### basename\n';  ra_one "$runner" "$dir" basename /a/b/c.txt .txt; printf '### exit=%d\n' "$?"; }
  has_applet dirname  && { printf '### dirname\n';   ra_one "$runner" "$dir" dirname /a/b/c.txt;     printf '### exit=%d\n' "$?"; }
  # ping: the OPTIONS are the case (FEATURE_FANCY_PING above). Unprivileged it
  # stops at the socket with "permission denied" on both sides; with ICMP
  # sockets allowed, the round-trip times differ run to run, so that line goes.
  has_applet ping && { printf '### ping -q -c 1 -W 1\n'; ra_one "$runner" "$dir" ping -q -c 1 -W 1 127.0.0.1 2>&1 | grep -v 'round-trip'; printf '### exit=%d\n' "${PIPESTATUS[0]}"; }
  return 0
}

run_cases() {   # $1 = runner, $2 = install dir
  local runner="$1" dir="$2"
  if [ "$NAPPLETS" -eq 1 ]; then
    run_cat_cases "$runner" "$dir/busybox"
    return
  fi
  run_dispatch_cases "$runner" "$dir"
  has_applet cat  && run_cat_cases  "$runner" "$dir/cat"
  has_applet echo && run_echo_cases "$runner" "$dir"
  has_applet ash  && run_ash_cases  "$runner" "$dir"
  run_coreutils_cases "$runner" "$dir"
  run_realargs_cases  "$runner" "$dir"
  return 0
}

RC=0
NSKIP=0   # targets that never ran at all -- see the verdict block

make_wrappers() {
  # One wrapper .c per translation unit, each carrying the SAME preamble the
  # unity's preamble supplies -- busybox's real build force-includes
  # include/autoconf.h (Makefile.flags) and NO busybox header includes it, so
  # this is what `gcc -include include/autoconf.h` does, spelled as source.
  #
  # Spelled as source DELIBERATELY, not for want of the flag: pxx grew
  # `-include <file>' since this was written (the note here used to say it had
  # none). Putting it in the file keeps the wrapper self-contained and hands
  # gcc and pxx a byte-identical translation unit, so a divergence cannot come
  # from one side's command line. Getting this wrong is not a compile error you
  # would recognise: ~2500 IF_FEATURE_XXX(...) macros go undefined and each
  # invocation reaches the parser as an identifier applied to a parenthesised
  # expression, which reads as a macro-expansion bug in the C frontend --
  # `stray token at top level', `expected '')'' before IF_FEATURE_GREP_CONTEXT'
  # and `undeclared identifier ''size_t'' used as value' all came from exactly
  # that on 2026-09-02, in three different files, and were briefly filed as
  # three separate compiler defects.
  #
  # BUILT ONCE AND SHARED BY BOTH SIDES. Now that the oracle also compiles
  # separately, pxx and gcc must be handed the SAME translation units, or the
  # comparison is between two different programs rather than two compilers.
  sed -n '1,/^#include "libbb\/appletlib.c"$/p' "$CATUNITY" | sed '$d' > "$WORK/preamble.h"
  grep -q '^#include "include/autoconf.h"$' "$WORK/preamble.h" \
    || die "the unity preamble no longer includes autoconf.h -- every ENABLE_* would be undeclared and every applet would compile itself out"
  # The unity's own include list, so this compiles EXACTLY the translation
  # units the unity does. appletlib is added back: separate compilation has no
  # ordering constraint to work around, which is half the point of this mode.
  { printf '#include "libbb/appletlib.c"\n'; cat "$WORK/includes.txt"; } | while read -r inc; do
      printf '%s\n' "$inc" | sed 's|^#include "||; s|"$||'
    done > "$WORK/tulist.txt"
  [ -s "$WORK/tulist.txt" ] || die "the translation-unit list is empty -- there is nothing to compile separately"
  rm -rf "$WORK/wrap"; mkdir -p "$WORK/wrap"
  while read -r src; do
    tag="$(printf '%s' "$src" | tr / _ | sed 's/\.c$//')"
    make_one_wrapper "$src" "$tag"
  done < "$WORK/tulist.txt"
}

# One wrapper, so the cross-link's TU additions are built by the SAME code path
# as the initial list rather than by a second copy of the recipe. A second copy
# is how the preamble and the additions drift apart, and a TU compiled without
# the preamble fails in a way that reads as a compiler gap.
# THE TU LIST IS A HOST ARTEFACT AND THE POPULATION IS PER-TARGET, and that is
# true of the ORACLE too, which is why this is a function and not a block inside
# the target loop. busybox_unstripped.map records which archive members THIS
# BOX's link pulled, and that set is not architecture-independent. platform.h:
#
#     #if ULONG_MAX > 0xffffffff
#     /* inline 64-bit bswap only on 64-bit arches */
#     # define bb_bswap_64(x) bswap_64(x)
#     #endif
#
# On x86-64 the macro shadows the function, `libbb/bb_bswap_64.o' is never
# pulled, and it is ABSENT FROM THE MAP. At 32 bits the macro does not exist,
# every SWAP_BE64 becomes a real call, and the link fails on one undefined
# symbol after every object compiled cleanly. Measured 2026-09-02 on the pxx
# side and again 2026-09-04 on the `gcc -m32' oracle, which failed on the SAME
# symbol for the SAME reason -- it is a property of the WIDTH and not of the
# compiler, so a copy of this logic that lived only on the subject's side would
# have been the copy that stays right while the oracle's stayed broken.
#
# So a 32-bit link is allowed to GROW the list, and only by symbols the linker
# actually asked for -- the addition is derived from the failure, never guessed,
# and every one is printed. `lib.a' is the right source because it holds exactly
# what THIS config compiled: a member the config excludes was never built and
# cannot be added by accident.
#
# Every source THIS CONFIG COMPILED, read off the archives rather than off the
# disk: a `*.o' left behind by a previous config is a member of neither archive,
# so a stale object cannot become a candidate.
ARCHIVE_SRCS=""
archive_srcs() {
  [ -n "$ARCHIVE_SRCS" ] && { printf '%s' "$ARCHIVE_SRCS"; return 0; }
  ARCHIVE_SRCS=$(cd "$BB" && for a in $(ls */lib.a */*/lib.a 2>/dev/null); do
                   d=$(dirname "$a")
                   ar t "$a" 2>/dev/null | sed "s|^|$d/|; s|\.o$|.c|"
                 done | sort -u | while read -r c; do [ -f "$BB/$c" ] && printf '%s ' "$c"; done)
  printf '%s' "$ARCHIVE_SRCS"
}

# grow_and_link <label> <objdir> <outbin> <log> <linker cmd> <cc-one fn>
#   <cc-one fn> is called as: <fn> <wrapper.c> <out.o>   and must return
#   nonzero if that source does not compile for this side.
# Sets GL_RESOLVED to the number of translation units added, and returns the
# final linker status.
#
# IT DOES NOT TOUCH $WORK/tulist.txt. An earlier version appended, so that a
# later caller would inherit the discovery -- but the list is read at the top of
# EVERY target's compile loop, so an addition made for a 32-bit leg followed the
# run into the next target and made an x86-64 build compile one object the
# 64-bit map correctly says it does not need. The addition is a property of a
# (source, WIDTH) pair, exactly as a refusal is a property of a (TU, target)
# pair, and rediscovering it costs one failed link round and one compile.
grow_and_link() {
  gl_label="$1"; gl_objdir="$2"; gl_out="$3"; gl_log="$4"; gl_ld="$5"; gl_cc="$6"
  gl_rounds=0; GL_RESOLVED=0
  while ! $gl_ld -o "$gl_out" "$gl_objdir"/*.o >> "$gl_log" 2>&1; do
    gl_rounds=$((gl_rounds+1))
    [ "$gl_rounds" -le 3 ] || break
    gl_added=0
    for sym in $(grep -a -oE "undefined reference to \`[^']*'" "$gl_log" \
                 | sed "s/.*\`//; s/'$//" | sort -u); do
      # Candidates by TEXT, then decided by COMPILING. Asking the host archive
      # which member defines the symbol cannot work here: on x86-64
      # `libbb/bb_bswap_64.o' is an EMPTY object -- present in lib.a, defining
      # nothing -- so the host has no definition to point at. Only a build at
      # the target's width has one.
      # `</dev/null' IS LOAD-BEARING AND IS NOT TIDINESS. If archive_srcs comes
      # back empty -- which it does the moment anything upstream of it fails --
      # then `grep -lw SYM' has no file operands, so grep READS STDIN and the
      # whole harness blocks forever with no output and no error. Measured
      # 2026-09-04: two runs sat in `grep -lw bb_bswap_64' for twenty minutes,
      # visible only in ps. A hang is the one failure mode a log cannot show.
      gl_cands=$(archive_srcs)
      if [ -z "$gl_cands" ]; then
        printf '  note    %-8s no configured sources to search for `%s` -- the archive scan came back empty\n' \
               "$gl_label" "$sym"
        continue
      fi
      for cand in $(cd "$BB" && grep -lw "$sym" $gl_cands </dev/null 2>/dev/null); do
        [ -f "$gl_objdir/$(printf '%s' "${cand%.c}" | tr '/' '_').o" ] && continue
        gl_tag=$(printf '%s' "${cand%.c}" | tr '/' '_')
        make_one_wrapper "$cand" "$gl_tag"
        "$gl_cc" "$WORK/wrap/$gl_tag.c" "$WORK/cand.o" >> "$gl_log" 2>&1 || continue
        nm -g --defined-only "$WORK/cand.o" 2>/dev/null | grep -qw "$sym" || continue
        mv "$WORK/cand.o" "$gl_objdir/$gl_tag.o"
        printf '  note    %-8s +%s (defines `%s` for this width; the host object is empty, so the map omits it)\n' \
               "$gl_label" "$cand" "$sym"
        gl_added=$((gl_added+1))
        break
      done
    done
    rm -f "$WORK/cand.o"
    GL_RESOLVED=$((GL_RESOLVED+gl_added))
    # A round that resolved nothing will fail identically forever, and retrying
    # would bury the real diagnostic under three copies of itself. It is also
    # REPORTED rather than merely broken out of: "the link failed and I could
    # find nothing to add" and "the link succeeded first time" are the same
    # silence in a log skim, and telling them apart is the whole subject here.
    if [ "$gl_added" -eq 0 ]; then
      printf '  note    %-8s link failed and no configured source defines the missing symbol(s) at this width\n' "$gl_label"
      break
    fi
  done
  [ "$gl_rounds" -eq 0 ] || [ "$GL_RESOLVED" -eq 0 ] \
    || printf '  note    %-8s the host map was short %d translation unit(s) at this width\n' "$gl_label" "$GL_RESOLVED"
  $gl_ld -o "$gl_out" "$gl_objdir"/*.o >> "$gl_log" 2>&1
}

make_one_wrapper() {
  { cat "$WORK/preamble.h"; printf '#include "%s"\n' "$1"; } > "$WORK/wrap/$2.c"
}

# -std=gnu99 because BUSYBOX SAYS SO. Its own Makefile.flags carries
# `CPPFLAGS += $(call cc-option,-std=gnu99,)', so every object in the tree's own
# build is compiled that way, and an oracle that uses the compiler's default
# standard is not building the same program. On a modern gcc the default is C23,
# where `nullptr' is a keyword: miscutils/bc.c uses it as an ORDINARY IDENTIFIER
# and the oracle refused the file ("expected identifier or `(' before
# `nullptr'") while busybox's own build of the identical source succeeded during
# configure, three minutes earlier in the same run. Measured 2026-09-02 at 257
# applets. This is not relaxing the oracle to let a subject pass -- pxx never
# saw the file, and the fix is to compile the program the way the program says
# it must be compiled.
# --build-only skips BOTH oracle blocks: this one and the 32-bit/upstream block
# below (bracketed by the same test, left unindented to keep the diff readable).
if [ "$BUILDONLY" -eq 0 ]; then
command -v gcc >/dev/null 2>&1 || die "gcc is the oracle and is not installed"

if [ "$SEPARATE" -eq 1 ]; then
  # ---- oracle: gcc, ALSO SEPARATELY ------------------------------------------
  # THE UNITY CANNOT BE THIS MODE'S ORACLE PAST ABOUT 26 APPLETS, and the reason
  # is gcc's rather than pxx's: busybox's `struct globals` pattern is one
  # namespace claim per applet, so a wide unity does not compile for ANYONE.
  # Keeping a unity oracle would therefore cap separate compilation at the
  # unity's ceiling -- the exact ceiling this mode exists to remove. Both sides
  # now build the same wrappers the same way and only the compiler differs,
  # which is what the comparison was always about.
  make_wrappers
  rm -rf "$WORK/objg"; mkdir -p "$WORK/objg"
  while read -r src; do
    tag="$(printf '%s' "$src" | tr / _ | sed 's/\.c$//')"
    ( cd "$BB" && gcc -w -O2 -std=gnu99 -D_GNU_SOURCE -DBB_VER="\"$BBVER\"" $INC \
        -c "$WORK/wrap/$tag.c" -o "$WORK/objg/$tag.o" ) >> "$WORK/oracle_sep.log" 2>&1 \
      || die "gcc could NOT compile $src separately -- no oracle, so no result. See $WORK/oracle_sep.log"
  done < "$WORK/tulist.txt"
  ngobj=$(ls "$WORK/objg"/*.o 2>/dev/null | wc -l)
  [ "$ngobj" -gt 1 ] || die "the gcc oracle produced $ngobj object(s) -- nothing here that a unity build would not also prove"
  gcc -o "$WORK/oracle_gcc" "$WORK/objg"/*.o >> "$WORK/oracle_sep.log" 2>&1 \
    || die "the gcc oracle's $ngobj objects did not link -- see $WORK/oracle_sep.log"
  ORACLE_KIND="gcc separate build, $ngobj objects ("
else
  # ---- oracle: gcc on the same unity ----------------------------------------
  ( cd "$BB" && gcc -w -O2 -std=gnu99 -D_GNU_SOURCE -DBB_VER="\"$BBVER\"" $INC -o "$WORK/oracle_gcc" "$UNITY" ) \
    || die "gcc could NOT build the unity -- no oracle, so no result"
  ORACLE_KIND="gcc unity build ("
fi
install_bin "$WORK/g" "$WORK/oracle_gcc"
run_cases "" "$WORK/g" > "$WORK/oracle_gcc.out" 2>&1
NCASES="$(count_cases "$WORK/oracle_gcc.out")"
# A comparison over zero cases is the failure this whole script is shaped
# against: cmp of two empty transcripts is GREEN and means nothing. The count
# is load-bearing, so it is asserted rather than merely printed.
[ "$NCASES" -gt 0 ] || die "the oracle transcript holds no cases -- a byte-identical result over nothing is not a result"
printf '  ORACLE  %s%d cases)\n' "$ORACLE_KIND" "$NCASES"
fi   # BUILDONLY

# ---- the ORACLE HAS A WIDTH, and until 2026-09-04 it was always 64 ----------
# THE ORACLE ABOVE IS BUILT WITH PLAIN `gcc', SO IT IS AN x86-64 BINARY. Diffing
# a 32-bit subject against it is not a comparison of two compilers; it is a
# comparison of two WIDTHS, and every row whose answer depends on sizeof(long)
# reports a FAIL that reads exactly like a code-generation bug.
#
# Measured 2026-09-04 at 394 applets, i386, and this is what the fix is for:
# 937 of 938 cases were byte-identical and the one that was not was
# `expr 2147483647 + 1'.
#
#     gcc native   sizeof(arith_t)=8   2147483648
#     gcc -m32     sizeof(arith_t)=4  -2147483648
#     pxx i386     sizeof(arith_t)=4  -2147483648
#     pxx native   sizeof(arith_t)=8   2147483648
#
# busybox's coreutils/expr.c has `typedef long arith_t' whenever
# CONFIG_EXPR_MATH_SUPPORT_64 is off, which is this config. pxx AGREES WITH gcc
# AT BOTH WIDTHS; the harness was the only thing that was wrong, and it had been
# wrong for every 32-bit target since --targets learned to take one.
#
# THE FAILURE MODE THIS REPLACES IS THE DANGEROUS DIRECTION. It cannot make a
# broken compiler look green -- it makes a correct one look broken -- so nothing
# shipped because of it. What it cost is triage: a FAIL on a row like this is
# indistinguishable from a real 64-bit-arithmetic defect until someone builds
# the 32-bit oracle by hand, and the i386 leg could never report GREEN at all.
#
# IF gcc CANNOT BUILD 32-BIT HERE, 32-BIT TARGETS ARE NOT COMPARED. They still
# compile and link and those numbers still print. Falling back to the 64-bit
# oracle is exactly the bug, and a skip that says so out loud is the only honest
# other option -- `no multilib' must not read as `verified'.
target_bits() {
  case "$1" in
    x86_64|aarch64) printf '64\n' ;;
    *)              printf '32\n' ;;
  esac
}

NOCMP=0        # targets that BUILT but were never compared to an oracle
NCMP=0         # targets that were actually compared to an oracle (PASS or FAIL)
if [ "$BUILDONLY" -eq 0 ]; then
WANT32=0
for t in $TARGETS; do
  [ "$(target_bits "$t")" = 32 ] && WANT32=1
done

ORACLE32=""       # transcript path, empty if there is no 32-bit oracle
ORACLE32_WHY=""   # why not, printed once per 32-bit target
NCASES32=0
if [ "$WANT32" -eq 1 ]; then
  if ! printf 'int main(void){return 0;}\n' > "$WORK/m32probe.c" \
     || ! gcc -m32 -o "$WORK/m32probe" "$WORK/m32probe.c" >> "$WORK/oracle_sep.log" 2>&1; then
    ORACLE32_WHY="gcc cannot build 32-bit on this host (no multilib?)"
  else
    if [ "$SEPARATE" -eq 1 ]; then
      rm -rf "$WORK/objg32"; mkdir -p "$WORK/objg32"
      o32fail=""
      while read -r src; do
        tag="$(printf '%s' "$src" | tr / _ | sed 's/\.c$//')"
        ( cd "$BB" && gcc -m32 -w -O2 -std=gnu99 -D_GNU_SOURCE -DBB_VER="\"$BBVER\"" $INC \
            -c "$WORK/wrap/$tag.c" -o "$WORK/objg32/$tag.o" ) >> "$WORK/oracle_sep.log" 2>&1 \
          || { o32fail="$src"; break; }
      done < "$WORK/tulist.txt"
      if [ -n "$o32fail" ]; then
        ORACLE32_WHY="gcc -m32 could not compile $o32fail (see oracle_sep.log)"
      else
        # THE ORACLE NEEDS THE SAME LINK GROWTH THE SUBJECT NEEDS, and it needs
        # it for the same reason: `libbb/bb_bswap_64.c' is absent from the host
        # map because at 64 bits platform.h shadows the function with a macro.
        # Measured 2026-09-04: the first `gcc -m32' oracle at 394 applets
        # compiled all 521 objects and died at the link on `hidden symbol
        # bb_bswap_64 isn't defined', which is the identical failure the pxx
        # i386 leg had already learned to resolve in the same run. Sharing the
        # resolver rather than copying it is the point -- a copy here would be
        # the one that goes stale.
        cc_one_g32() {   # $1 = wrapper .c, $2 = out .o
          ( cd "$BB" && gcc -m32 -w -O2 -std=gnu99 -D_GNU_SOURCE -DBB_VER="\"$BBVER\"" $INC \
              -c "$1" -o "$2" )
        }
        grow_and_link "oracle32" "$WORK/objg32" "$WORK/oracle_gcc32" "$WORK/oracle_sep.log" "gcc -m32" cc_one_g32 \
          || ORACLE32_WHY="the gcc -m32 objects did not link (see oracle_sep.log)"
      fi
    else
      ( cd "$BB" && gcc -m32 -w -O2 -std=gnu99 -D_GNU_SOURCE -DBB_VER="\"$BBVER\"" $INC \
          -o "$WORK/oracle_gcc32" "$UNITY" ) >> "$WORK/oracle_sep.log" 2>&1 \
        || ORACLE32_WHY="gcc -m32 could not build the unity (see oracle_sep.log)"
    fi
  fi

  if [ -z "$ORACLE32_WHY" ]; then
    install_bin "$WORK/g32" "$WORK/oracle_gcc32"
    run_cases "" "$WORK/g32" > "$WORK/oracle_gcc32.out" 2>&1
    NCASES32="$(count_cases "$WORK/oracle_gcc32.out")"
    if [ "$NCASES32" -ne "$NCASES" ]; then
      die "the 32-bit oracle ran $NCASES32 cases and the 64-bit one ran $NCASES -- these two transcripts are not the same experiment and diffing a subject against either would be comparing different case sets"
    fi
    # POSITIVE CONTROL, and it is the reason this whole block exists: if the two
    # oracles are byte-identical then no case in this run can tell the widths
    # apart, and building a second oracle bought nothing. That is not a failure
    # of the run -- it is a failure of THIS CHANGE to be load-bearing, and it
    # must be visible rather than inferred, because a silent no-op here restores
    # the old behaviour exactly.
    if cmp -s "$WORK/oracle_gcc.out" "$WORK/oracle_gcc32.out"; then
      printf '  ORACLE  gcc -m32 build, %d cases -- IDENTICAL to the 64-bit oracle, so no case in this set is width-dependent\n' "$NCASES32"
    else
      printf '  ORACLE  gcc -m32 build, %d cases (%d row(s) differ from the 64-bit oracle -- that is the width, not a defect)\n' \
             "$NCASES32" "$(diff -a "$WORK/oracle_gcc.out" "$WORK/oracle_gcc32.out" | grep -c '^<')"
    fi
    ORACLE32="$WORK/oracle_gcc32.out"
  fi
fi

# ---- second oracle: upstream's own separately-linked binary -----------------
UPSTREAM=""
for cand in "$BB/busybox_$(printf '%s' "$APPLETS" | tr 'a-z' 'A-Z')" "$BB/busybox"; do
  [ -x "$cand" ] && { UPSTREAM="$cand"; break; }
done
if [ -n "$UPSTREAM" ]; then
  install_bin "$WORK/u" "$UPSTREAM"
  run_cases "" "$WORK/u" > "$WORK/oracle_upstream.out" 2>&1
  # The unity PINS BB_EXTRA_VERSION (see the preamble); upstream's binary has
  # whatever AUTOCONF_TIMESTAMP its libbb/messages.o was built with, which
  # busybox does not rebuild when only that stamp moves. The banner is
  # therefore build metadata on this one axis and is normalised out of THIS
  # comparison only -- the gcc-vs-pxx comparison below stays byte-exact, both
  # sides being built from the same pinned unity. Nothing else is normalised.
  norm_banner() {
    sed 's/^BusyBox v[^ ]* (.*) multi-call binary\.$/BusyBox vX (X) multi-call binary./'
  }
  norm_banner < "$WORK/oracle_gcc.out"      > "$WORK/oracle_gcc.norm"
  norm_banner < "$WORK/oracle_upstream.out" > "$WORK/oracle_upstream.norm"
  # Positive control: the normaliser must actually have fired, or this comparison
  # silently becomes the un-normalised one it was written to replace.
  #
  # SCOPED TO THE POPULATION THAT HAS A BANNER, AND ASSERTED BOTH WAYS. The
  # control was right to exist and was drawn from the wrong population: at ONE
  # applet run_cases takes the run_cat_cases branch and never calls
  # run_dispatch_cases, which is the only thing that runs `--help` or the bare
  # multi-call binary -- so the transcript legitimately contains NO banner and
  # this assert could not fire by construction. Rung 1 is this script's own
  # stated success criterion and it died on that for nine days, unnoticed
  # because the recent busybox work is all at 2..394 applets, where the banner
  # IS printed and the control is correct.
  #
  # THE COST WAS THE MESSAGE, NOT JUST THE EXIT: "either the banner format
  # changed or these transcripts never print it" sent a reader after a busybox
  # or harness regression that did not exist.
  #
  # NOT WEAKENED TO `|| true` -- that is the silent no-op this control was
  # written to prevent. The one-applet arm asserts the COMPLEMENT instead, so
  # both populations have a guard that can fail: with no dispatch cases there
  # must be no banner, and a banner appearing here means run_cases changed shape
  # and the normaliser is now silently in play on a transcript nobody scoped it
  # for.
  if [ "$NAPPLETS" -eq 1 ]; then
    grep -q '^BusyBox v' "$WORK/oracle_gcc.out" \
      && die "a banner appeared in a ONE-APPLET transcript, which run_cases cannot produce -- it takes the run_cat_cases branch and never calls run_dispatch_cases. Either run_cases changed shape or an applet now prints one, and in both cases the banner normaliser is silently in play on a comparison nobody scoped it for"
  else
    grep -q '^BusyBox vX (X) multi-call binary\.$' "$WORK/oracle_gcc.norm" \
      || die "the banner normaliser matched nothing -- either the banner format changed or these transcripts never print it, and in both cases this comparison is not the one it claims to be"
  fi
  if cmp -s "$WORK/oracle_gcc.norm" "$WORK/oracle_upstream.norm"; then
    printf '  ORACLE  %s agrees with the gcc build\n' "$(basename "$UPSTREAM")"
  else
    printf '  FAIL    the two ORACLES disagree -- our gcc build is not equivalent to upstream'"'"'s\n'
    diff -a "$WORK/oracle_gcc.norm" "$WORK/oracle_upstream.norm" | head -20
    RC=1
  fi
else
  printf '  note    no separately-linked busybox in the tree; gcc unity is the only oracle\n'
fi
fi   # BUILDONLY

# ---- --separate: what this HOST can actually do, per target -------------------
# THE OLD REFUSAL WAS ONE SENTENCE FOR THREE DIFFERENT FACTS -- "--emit-obj has
# no object writer for this target" -- and it was false for two of the four
# targets it printed it for, which is the third time that same list has gone
# stale in a message. So this asks the tools instead of naming them. Three
# INDEPENDENT questions, and a target has to answer all three:
#
#   1. can pxx emit an object for it?      measured by emitting one
#   2. is there a linker HERE that links   measured by linking that object
#      that object?
#   3. does the result run HERE?           measured by running it
#
# Measured 2026-09-02 on this box: x86_64 and i386 answer yes to all three.
# riscv32 HAS an object writer and there is no riscv linker installed, so it
# stops at 2 -- a different sentence from aarch64/arm32, which stop at 1. And
# xtensa is named in the compiler's own "supported:" list and stops at 1 anyway,
# on `prologue slot zero-init not implemented' -- which is exactly why the
# question is asked of the compiler and not of a list of target names.
#
# The linker CANDIDATES are the one thing that must be spelled out (you cannot
# probe for a command you cannot name), but nothing is believed: each is tried
# against a real object for that target and the first that links AND runs wins.
sep_probe() {
  spt="$1"
  SEP_LD=""; SEP_WHY=""
  if [ "$spt" = "x86_64" ]; then sptf=""; sprun=""
  else sptf="--target=$spt"; sprun="$ROOT/tools/run_target.sh $spt"; fi
  printf 'int main(void){return 0;}\n' > "$WORK/sepprobe.c"
  if ! "$COMPILER" --emit-obj $sptf "$WORK/sepprobe.c" "$WORK/sepprobe_$spt.o" \
       > "$WORK/sepprobe_$spt.log" 2>&1; then
    SEP_WHY="pxx cannot emit an object for it: $(grep -a -E 'error:' "$WORK/sepprobe_$spt.log" | head -1)"
    return 1
  fi
  # --freestanding: link with `ld -nostdlib' over OUR objects plus OUR entry
  # stub, and nothing else. The candidate goes through the SAME probe as every
  # other one below -- it has to link a real object AND run the result -- so a
  # stub that assembles and then faults is a SKIP with a reason, not a green.
  #
  # WHAT THIS MODE IS FOR, and the scope it must not grow past: it captures the
  # 2026-09-16 measurement that a pxx-built busybox needs no libc, so that claim
  # is re-derivable in one command instead of living in a /tmp directory. The
  # end state is a pxx --link mode (feature-a-pxx-cannot-link-its-own-objects,
  # route 2), which removes the assembler and this file with it. This is not
  # that, and reading it as a sanctioned architecture would be wrong.
  # --pxx-link: the compiler IS the linker and supplies its own _start, so
  # there is no stub to find and nothing to assemble. The candidate still has
  # to link a real object AND run it, and still has to come out with no
  # PT_INTERP, exactly like the ld candidate below.
  if [ "$PXXLINK" -eq 1 ]; then
    if [ "$spt" != "x86_64" ]; then
      SEP_WHY="--pxx-link is x86-64 only: pascal26 --link consumes the x86-64 object writer's output"
      return 1
    fi
    spld="$COMPILER --link"
    if ! $spld -o "$WORK/sepprobe_$spt.bin" "$WORK/sepprobe_$spt.o" \
         >> "$WORK/sepprobe_$spt.log" 2>&1; then
      SEP_WHY="--pxx-link: pascal26 --link could not link a one-object probe: $(grep -a -v '^ok:' "$WORK/sepprobe_$spt.log" | tail -1)"
      return 1
    fi
    if ! $sprun "$WORK/sepprobe_$spt.bin" >> "$WORK/sepprobe_$spt.log" 2>&1; then
      SEP_WHY="--pxx-link: the probe LINKED and then did not run -- see $WORK/sepprobe_$spt.log"
      return 1
    fi
    if readelf -lW "$WORK/sepprobe_$spt.bin" 2>/dev/null | grep -q INTERP; then
      SEP_WHY="--pxx-link: the probe has an INTERP segment, so this mode would be measuring something else"
      return 1
    fi
    SEP_LD="$spld"
    return 0
  fi
  if [ "$FREESTANDING" -eq 1 ]; then
    # ASK THE FILESYSTEM, DO NOT ASSERT THE TARGET LIST. This read `[ "$spt" !=
    # "x86_64" ]` for an hour and that is the same stale-name trap the --separate
    # note above records: a hardcoded target set is wrong the day someone adds a
    # stub, and it is wrong SILENTLY, by refusing something that now works.
    if [ ! -f "$ROOT/tools/pxxcrt_$spt.S" ]; then
      SEP_WHY="--freestanding needs an entry stub for this psABI and tools/pxxcrt_$spt.S does not exist (the stub is per-psABI: it reads argc/argv/envp off the entry stack and walks .init_array, neither of which is portable)"
      return 1
    fi
    # And the linker has to be one that can link THAT target. Only the native
    # case is wired: a cross stub would also want a cross ld, which nothing here
    # has been measured against, so say so rather than trying `ld` and failing
    # somewhere less legible.
    if [ "$spt" != "x86_64" ] && ! command -v "$spt-linux-gnu-ld" >/dev/null 2>&1; then
      SEP_WHY="--freestanding found tools/pxxcrt_$spt.S but no $spt-linux-gnu-ld to link it with"
      return 1
    fi
    if [ "$spt" = "x86_64" ]; then fsld="ld"; else fsld="$spt-linux-gnu-ld"; fi
    if ! gcc -c -o "$WORK/pxxcrt_$spt.o" "$ROOT/tools/pxxcrt_$spt.S" \
         >> "$WORK/sepprobe_$spt.log" 2>&1; then
      SEP_WHY="--freestanding could not assemble tools/pxxcrt_$spt.S: $(grep -a -E 'rror' "$WORK/sepprobe_$spt.log" | head -1)"
      return 1
    fi
    spld="$fsld -static -nostdlib -e _start"
    [ "$FSECT" -eq 1 ] && spld="$spld --gc-sections"
    spld="$spld $WORK/pxxcrt_$spt.o"
    if ! $spld -o "$WORK/sepprobe_$spt.bin" "$WORK/sepprobe_$spt.o" \
         >> "$WORK/sepprobe_$spt.log" 2>&1; then
      SEP_WHY="--freestanding: ld -nostdlib could not link a one-object probe: $(grep -a -E 'rror|undefined' "$WORK/sepprobe_$spt.log" | head -1)"
      return 1
    fi
    # $sprun, not a bare exec: for a cross target the probe has to go through
    # tools/run_target.sh like every other candidate below. (The ASSEMBLER above
    # is still native `gcc' -- a cross stub would need a cross assembler wired
    # too. Unreachable today because no cross pxxcrt_*.S exists, and said here
    # so the next person to add one knows it is the second half of the job.)
    if ! $sprun "$WORK/sepprobe_$spt.bin" >> "$WORK/sepprobe_$spt.log" 2>&1; then
      SEP_WHY="--freestanding: the probe LINKED and then did not run, which is the entry stub's failure and not the linker's -- see $WORK/sepprobe_$spt.log"
      return 1
    fi
    # THE CONTROL, and it is the whole reason this mode can be believed: assert
    # the probe carries NO PT_INTERP. A dynamic binary here would mean the
    # candidate below was silently used instead, and every downstream case would
    # still pass -- a green measuring the gcc path and calling it freestanding.
    if readelf -lW "$WORK/sepprobe_$spt.bin" 2>/dev/null | grep -q INTERP; then
      SEP_WHY="--freestanding: the probe linked with an INTERP segment, so it is not freestanding and this mode would be measuring something else"
      return 1
    fi
    SEP_LD="$spld"
    return 0
  fi
  for spld in "gcc" "gcc -m32" "$spt-linux-gnu-gcc" "$spt-linux-gcc"; do
    command -v "${spld%% *}" >/dev/null 2>&1 || continue
    $spld -o "$WORK/sepprobe_$spt.bin" "$WORK/sepprobe_$spt.o" \
      >> "$WORK/sepprobe_$spt.log" 2>&1 || continue
    # Linking is not enough: a linker that accepts the object and produces
    # something this host cannot execute leaves the run half failing later,
    # far from its cause.
    $sprun "$WORK/sepprobe_$spt.bin" >> "$WORK/sepprobe_$spt.log" 2>&1 || continue
    SEP_LD="$spld"
    return 0
  done
  SEP_WHY="pxx emits objects for it, but no linker on THIS host links and runs one (tried: gcc, gcc -m32, $spt-linux-gnu-gcc, $spt-linux-gcc)"
  return 1
}

# ---- subjects ---------------------------------------------------------------
# --build-only's per-target report. A smoke, not a comparison: the applet list
# must name exactly the configured applets, and one applet must produce a known
# output. It proves the binary RUNS and dispatches; it says nothing about the
# 600-odd cases the differential runs.
build_only_report() {   # $1 = target, $2 = runner, $3 = binary
  local t="$1" runner="$2" bin="$3" got want smoke
  mkdir -p "$BOOUT" || die "cannot create --out $BOOUT"
  cp "$bin" "$BOOUT/busybox_$t" || die "cannot copy the binary to $BOOUT"
  printf '  built   %-8s %s (%d bytes)\n' "$t" "$BOOUT/busybox_$t" "$(stat -c%s "$bin")"
  if [ "$NAPPLETS" -gt 1 ]; then
    got="$(run_one "$runner" "$WORK/p_$t/busybox" --list 2>&1 | LC_ALL=C sort -u)"
    want="$(enabled_applets)"
    if [ "$got" != "$want" ]; then
      printf '  FAIL    %-8s `busybox --list` does not name the configured applets\n' "$t"
      diff <(printf '%s\n' "$want") <(printf '%s\n' "$got") | head -10
      return 1
    fi
    printf '  applets %-8s %s\n' "$t" "$(printf '%s' "$got" | tr '\n' ' ')"
  fi
  if has_applet echo; then
    smoke="$(run_one "$runner" "$WORK/p_$t/echo" pxx built busybox 2>&1)"; want="pxx built busybox"
  elif has_applet cat; then
    smoke="$(run_one "$runner" "$WORK/p_$t/cat" 2>&1)"; want="piped-stdin"
  else
    printf '  note    %-8s no echo or cat in the applet list, so no smoke applet was run\n' "$t"
    return 0
  fi
  if [ "$smoke" != "$want" ]; then
    printf '  FAIL    %-8s smoke applet printed [%s], expected [%s]\n' "$t" "$smoke" "$want"
    return 1
  fi
  printf '  PASS    %-8s smoke applet printed [%s]\n' "$t" "$smoke"
}

for t in $TARGETS; do
  out="$WORK/pxx_$t"
  if [ "$t" = "x86_64" ]; then targflag=""; runner=""
  else targflag="--target=$t"; runner="$ROOT/tools/run_target.sh $t"; fi

  if [ "$SEPARATE" -eq 1 ]; then
    if ! sep_probe "$t"; then
      printf '  note    %-8s skipped: %s\n' "$t" "$SEP_WHY"
      NSKIP=$((NSKIP+1))
      continue
    fi
    rm -rf "$WORK/obj"; mkdir -p "$WORK/obj" "$WORK/tu"
    nobj=0; objfail=0
    while read -r src; do
      tag="$(printf '%s' "$src" | tr / _ | sed 's/\.c$//')"
      # Each compile gets its OWN log, and the shared one is built by appending
      # them. The previous version compiled into the shared log and reported
      # `grep error: | tail -1' over the whole thing -- which is not this file's
      # error, it is the most recent error ANY file produced, and it silently
      # becomes a previous file's error the moment this compile's message is not
      # matched. Measured 2026-09-02 at 400 TUs: six FAIL lines (httpd.c,
      # telnetd.c, tls_sp_c32.c, dhcpc.c, fallocate.c, switch_root.c) all carried
      # bc.c's `zbc_parse_stmt_allow_NLINE_before' error, and the four real
      # causes (inline asm, a >256-byte local string array, statfs, tcsetpgrp)
      # appeared nowhere against a filename. Reading that report, you fix bc.c
      # seven times.
      # $targflag, and its absence here was INVISIBLE while this mode refused
      # every target but x86_64: the objects were all built for the HOST, which
      # is what x86_64 wanted anyway. The moment sep_probe let i386 through, the
      # link said `i386:x86-64 architecture of input file libbb_xfuncs.o is
      # incompatible with i386 output' -- 28 host objects handed to `gcc -m32'.
      # A flag that is correct for the only case a guard admits is not a flag
      # anyone has tested.
      if ( cd "$BB" && "$COMPILER" --emit-obj $targflag $OBJFLAGS $INC "$WORK/wrap/$tag.c" "$WORK/obj/$tag.o" ) \
           > "$WORK/tu/$tag.log" 2>&1; then
        nobj=$((nobj+1))
      else
        objfail=$((objfail+1))
        # -a because a build log holds compiler output and one bad byte makes
        # grep answer `binary file matches' and print nothing -- the same loud
        # failure that looks like a result as in the link block below.
        why="$(grep -a -E 'error:' "$WORK/tu/$tag.log" | head -1)"
        # An empty `why' is a REPORT, not a blank: a compile that failed without
        # an error: line means the compiler died some other way (a signal, an
        # assertion), and printing nothing after the colon reads as if the tool
        # had nothing to say rather than as the finding it is.
        [ -n "$why" ] || why="(no error: line -- exit was nonzero, see $WORK/tu/$tag.log)"
        printf '  FAIL    %-8s %s did not become an object: %s\n' "$t" "$src" "$why"
      fi
      cat "$WORK/tu/$tag.log" >> "$WORK/build_$t.log"
    done < "$WORK/tulist.txt"
    # A link over zero objects is the same silent success as a diff over zero
    # cases, so the count is asserted rather than printed.
    nobj=$(ls "$WORK/obj"/*.o 2>/dev/null | wc -l)
    [ "$nobj" -gt 1 ] || die "separate mode produced $nobj object(s) -- there is nothing here that a unity build would not also prove"
    # Every source THIS CONFIG COMPILED, read off the archives rather than off
    # the disk: a `*.o' left behind by a previous config is a member of neither
    # archive, so a stale object cannot become a candidate. This is the search
    # space for a symbol the map did not predict, and nothing outside it can be
    # pulled in by accident.
    # THE TU LIST IS A HOST ARTEFACT AND THE POPULATION IS PER-TARGET.
    # busybox_unstripped.map records which archive members THIS BOX's link
    # pulled, and that set is not architecture-independent. platform.h:
    #
    #     #if ULONG_MAX > 0xffffffff
    #     /* inline 64-bit bswap only on 64-bit arches */
    #     # define bb_bswap_64(x) bswap_64(x)
    #     #endif
    #
    # On x86-64 the macro shadows the function, `libbb/bb_bswap_64.o' is never
    # pulled, and it is ABSENT FROM THE MAP. On i386 the macro does not exist,
    # every SWAP_BE64 becomes a real call, and the link fails on one undefined
    # symbol after all 265 objects compiled cleanly. Measured 2026-09-02.
    #
    # So a cross link is allowed to GROW the list, and only by symbols the
    # linker actually asked for -- the addition is derived from the failure,
    # never guessed, and every one is printed. `lib.a' is the right source
    # because it holds exactly what THIS config compiled: a member the config
    # excludes was never built and cannot be added by accident.
    cc_one_pxx() {   # $1 = wrapper .c, $2 = out .o
      ( cd "$BB" && "$COMPILER" --emit-obj $targflag $OBJFLAGS $INC "$1" "$2" )
    }
    if ! grow_and_link "$t" "$WORK/obj" "$out" "$WORK/build_$t.log" "$SEP_LD" cc_one_pxx; then
      nobj=$(ls "$WORK/obj"/*.o 2>/dev/null | wc -l)
      printf '  FAIL    %-8s %d objects did not link\n' "$t" "$nobj"
      # Two failure modes, not one. Grepping only for `undefined reference'
      # printed NOTHING for a link that died on multiple definitions -- the
      # exact failure -Wl,-z,muldefs used to hide -- so the report said the
      # link failed and refused to say why. A diagnostic that is silent on
      # half its population is the half you are about to spend an hour on.
      # -a on every one of these, for the same reason the transcript diff below
      # takes it: a build log holds compiler output, and one bad byte anywhere
      # in it makes grep answer "binary file matches" and print NOTHING. That is
      # not a silent failure -- it is a LOUD one that looks like a result, and it
      # printed exactly that for a 387-object link, twice, in place of the symbol
      # list this block exists to produce. Measured 2026-09-02.
      grep -a -oE "undefined reference to \`[^']*'" "$WORK/build_$t.log" | sort -u | head -10
      grep -a -oE "multiple definition of \`[^']*'" "$WORK/build_$t.log" | sort -u | head -10
      grep -a -E "^[^ ].*: (error|fatal)" "$WORK/build_$t.log" | sort -u | head -5
      RC=1; continue
    fi
    # The FLAGS are printed beside the size because this number is what the
    # crtl-per-object ticket is ranked on and `--dce' moves it by a factor. A
    # size reported without the flags that produced it is not comparable to the
    # next one anybody takes.
    printf '  note    %-8s %d objects linked separately with `%s` (%d bytes, per-TU flags: --emit-obj%s)\n' \
      "$t" "$nobj" "$SEP_LD" "$(stat -c%s "$out")" "${OBJFLAGS:+ $OBJFLAGS}"
    # THE CLAIM --freestanding EXISTS TO MAKE, asserted on the REAL binary and
    # not only on sep_probe's one-object probe. The probe proves the stub and
    # the linker work; this proves the thing 400 objects actually produced.
    # It must be able to FAIL: a PT_INTERP here means something linked this
    # dynamically, in which case every case below would still pass and the
    # whole mode would be reporting the gcc path under a freestanding name.
    if [ "$FREESTANDING" -eq 1 ]; then
      if readelf -lW "$out" 2>/dev/null | grep -q INTERP; then
        printf '  FAIL    %-8s --freestanding produced a binary with a PT_INTERP segment -- it is not freestanding\n' "$t"
        RC=1; continue
      fi
      # The complement, and it is the row that would catch a stub silently
      # dropped from the link: the entry symbol must be OURS. A binary whose
      # entry is `main' links, and segfaults, and a segfault in every case is
      # a difference the transcript diff reports as a difference -- but it
      # reports it as a busybox failure, which sends the reader to the wrong
      # subsystem. Name the cause here instead.
      fs_entry=$(readelf -hW "$out" 2>/dev/null | sed -n 's/.*Entry point address: *//p')
      fs_start=$(readelf -sW "$out" 2>/dev/null | awk '$8=="_start"{print $2; exit}')
      if [ -z "$fs_start" ]; then
        printf '  FAIL    %-8s --freestanding linked no `_start` -- tools/pxxcrt_%s.S did not make it into the link\n' "$t" "$t"
        RC=1; continue
      fi
      printf '  PASS    %-8s freestanding: no PT_INTERP, entry %s == _start at 0x%s, no libc\n' \
        "$t" "$fs_entry" "$fs_start"
    fi
  elif ! ( cd "$BB" && "$COMPILER" $targflag $INC "$UNITY" "$out" ) > "$WORK/build_$t.log" 2>&1; then
    printf '  FAIL    %-8s pxx could not build the unity\n' "$t"
    grep -v '^ok:' "$WORK/build_$t.log" | head -10
    RC=1; continue
  fi

  # An undefined-symbol import is a FAILURE here, not a warning to scroll past:
  # a busybox symbol crtl does not define means we emitted a reference gcc
  # folded away, and the binary dies before main with `symbol lookup error`.
  # It is also the exact shape rung 2 first broke on, so it gets a named check
  # rather than being left to whether some case happens to execute that path.
  if grep -q 'crtl does not define' "$WORK/build_$t.log"; then
    printf '  FAIL    %-8s emitted references gcc does not: %s\n' "$t" \
           "$(sed -n 's/.*crtl does not define \([^—]*\).*/\1/p' "$WORK/build_$t.log" | head -1)"
    RC=1; continue
  fi

  install_bin "$WORK/p_$t" "$out"
  if [ "$BUILDONLY" -eq 1 ]; then
    build_only_report "$t" "$runner" "$out" || RC=1
    continue
  fi
  # Per-case exit statuses are part of the compared OUTPUT (run_cases prints
  # them), so this call's own status carries no information and is ignored.
  run_cases "$runner" "$WORK/p_$t" > "$WORK/pxx_$t.out" 2>&1 || true

  # WHICH ORACLE -- see "the ORACLE HAS A WIDTH" above. A 32-bit target compared
  # against the 64-bit oracle is a width diff wearing the shape of a verdict.
  if [ "$(target_bits "$t")" = 32 ]; then
    if [ -z "$ORACLE32" ]; then
      printf '  note    %-8s NOT COMPARED: %s. The objects above built and linked; nothing here says they RUN correctly.\n' \
             "$t" "$ORACLE32_WHY"
      NOCMP=$((NOCMP + 1))
      continue
    fi
    oracle_out="$ORACLE32"; oracle_name="gcc -m32 oracle"
  else
    oracle_out="$WORK/oracle_gcc.out"; oracle_name="gcc oracle"
  fi

  NCMP=$((NCMP + 1))
  if cmp -s "$oracle_out" "$WORK/pxx_$t.out"; then
    printf '  PASS    %-8s byte-identical to the %s over %d cases\n' \
           "$t" "$oracle_name" "$NCASES"
  else
    printf '  FAIL    %-8s differs from the %s\n' "$t" "$oracle_name"
    # -a, like the oracle-vs-upstream diff above: a `cat bin.dat` case puts
    # NUL bytes in both transcripts, and without it this prints
    # "Binary files ... differ" and no divergence at all -- a FAIL you cannot
    # read is barely better than no FAIL.
    diff -a "$oracle_out" "$WORK/pxx_$t.out" | head -30
    RC=1
  fi
done

# THE VERDICT WORD IS WHAT GETS READ, AND `GREEN' MUST NOT BE THE WORD FOR A RUN
# THAT COMPARED NOTHING. A target that built and linked but had no oracle of its
# own width is not a pass -- the note above says so, and a note above a GREEN is
# read as GREEN. This is the same failure this script already refuses in two
# other places (a missing tree, and a transcript holding zero cases): a result
# over nothing that looks like a result. It is not RED either, because on a host
# without multilib no i386 run could ever be anything else, and a verdict that
# is permanently RED teaches people to ignore RED.
#
# AND A TARGET THAT NEVER RAN IS THE SAME HOLE ONE STEP EARLIER, which the
# paragraph above did not cover: `--separate --targets aarch64' prints one
# `note ... skipped' line and then GREEN, because sep_probe's `continue' is
# taken before anything can set RC, NCMP or NOCMP. Measured 2026-09-09 at
# 049c379fd2df: a run that compared NOTHING AT ALL -- no objects, no cases, no
# subject binary -- said GREEN and BUSYBOX-DIFF-COMPLETE, which is exactly the
# result-over-nothing this script refuses everywhere else. The positive token
# is per-RUN and cannot see it. NOCMP counts targets that BUILT and were not
# compared; NSKIP counts targets that did not build, and only the sum tells you
# whether any subject ran.
if [ "$RC" -eq 0 ] && [ "$NCMP" -eq 0 ] && [ "$NOCMP" -eq 0 ] && [ "$NSKIP" -gt 0 ]; then
  printf 'busybox-diff: NO RESULT -- all %d requested target(s) were skipped; nothing was built and nothing was compared (see the notes above)\n' "$NSKIP"
  printf 'BUSYBOX-DIFF-COMPLETE\n'
  exit 2
fi
if [ "$BUILDONLY" -eq 1 ]; then
  if [ "$RC" -ne 0 ]; then printf 'busybox-diff: BUILD-ONLY RED\n'
  else printf 'busybox-diff: BUILD-ONLY GREEN (no oracle ran; binaries in %s)\n' "$BOOUT"; fi
  printf 'BUSYBOX-DIFF-COMPLETE\n'
  exit "$RC"
fi
if [ "$RC" -ne 0 ]; then
  printf 'busybox-diff: RED\n'
elif [ "$NOCMP" -gt 0 ]; then
  printf 'busybox-diff: GREEN ON WHAT WAS COMPARED -- %d target(s) built and were NOT compared to any oracle (see the notes above)\n' "$NOCMP"
else
  printf 'busybox-diff: GREEN\n'
fi
printf 'BUSYBOX-DIFF-COMPLETE\n'
exit "$RC"
