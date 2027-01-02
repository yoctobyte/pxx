#!/usr/bin/env python3
"""testmgr.py — adaptive parallel test manager (feature-parallel-test-harness).

An alternative FRONT END to the existing Makefile gate: serial `make test`
stays the reference implementation.  This tool asks make what it would run
(`make -n <target>`), splits the recipe into independent compile+check jobs,
and schedules them adaptively against live cpu/memory headroom sampled from
/proc/stat and /proc/meminfo.

Design (ticket feature-parallel-test-harness):
  * declarative job list GENERATED from Makefile targets, never a rewrite
  * job cost classes (pascal26 compile / tiny run / qemu cross / corpus)
  * calibrated timeouts: a probe compile at startup scales every budget,
    so a Pi 1 gets minutes where a workstation gets seconds
  * per-job setsid process group -> kill is total (no orphan qemu)
  * memory watchdog: on pressure kill the NEWEST job and requeue it
  * global deadline, SIGINT = full teardown
  * tiers quick/limited/full, deterministic fixed-order report,
    exit code = gate verdict

Usage:
  tools/testmgr.py --tier quick|limited|full|opt [--jobs N] [--serial]
                   [--fail-fast] [--list] [--deadline SECS]
                   [--inject-hang]   # self-test: prove hang handling
  tools/testmgr.py --bench           # tracked benchmark run -> tstate/bench.tsv
"""

import argparse
import atexit
import collections
import filecmp
import fnmatch
import hashlib
import glob
import json
import os
import re
import shlex
import shutil
import signal
import subprocess
import sys
import tempfile
import threading
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import fsheadroom            # noqa: E402  (after the path insert)

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
# Stable, unique per CLONE (not per run): build outputs must not collide with a
# testmgr running in another checkout on the same box, but must still be reused
# across runs in THIS checkout (make's incrementality depends on it).
REPO_TAG = re.sub(r"[^A-Za-z0-9_-]", "-", REPO.strip("/"))[-40:]
COMPILER = os.environ.get("TESTMGR_COMPILER", "compiler/pascal26")

# ---------------------------------------------------------------- tiers ----
# Targets per tier, in REPORT order.  quick = inner loop; limited = quick +
# self-host fixedpoint chain (test-smoke prints both) + the native gate +
# C conformance; full = everything: cross targets + corpus.  Serial `make
# test` = test-core test-threads test-asm test-debug-g lib-fpc-clean.
TIERS = {
    "quick": ["test-quick"],
    # test-nilpy: MAINLINE and gated (CLAUDE.md puts Track N as a peer of C),
    # but it was in no tier at all — so 238 of the 309 .npy files the Makefile
    # compiles were invisible to the watcher and `make test-nilpy` could be RED
    # while the full tier reported GREEN (measured 2026-08-01).
    #
    # It sits in limited/full, NOT native. Enrolling all ~300 jobs at native
    # took the fast verdict from ~104s to ~235s — and native is the tier dev
    # boxes gate their pushes on, so that is the one number T must not inflate.
    # The fast NilPy signal instead comes from the quick-tier canary
    # (test/quick_canary_nilpy.npy, feature-t-quick-canary-for-nilpy-and-c):
    # broad-not-deep, ~1s, catches gross breakage. Coverage stays here.
    "native": [            # fast watcher verdict: all native, no qemu/
        "test-smoke",      # corpus/conformance — cross runs in the full
        "test-core", "test-threads", "test-asm", "test-debug-g",   # backfill
        "lib-fpc-clean",
    ],
    # test-uforth: same hole test-nilpy was in, found 2026-08-08 —
    # `grep -c uforth tools/testmgr.py` was 0, so the densest NilPy regression
    # signal in the tree (~4300 lines of unmodified Python + a layered .UFO
    # stdlib, differential against CPython) was protected only by somebody
    # remembering to type `make test-uforth`. limited+full, NOT native: it is
    # ~46 s and native is the tier dev boxes gate their pushes on. Placement
    # matches test-nilpy for the same reason.
    # TIER 1 — native depth, ALL frontends, no qemu.
    #
    # The hunt is two-dimensional: test cases x platforms. Both axes cost, and
    # they are NOT equally valuable — native depth pays more per minute right
    # now, so it must be runnable WITHOUT paying for platform breadth
    # (task-t-pin-fast-track-t-owns-verification, deliverable 2).
    #
    # `limited` already meant "the tier for a box that cannot run qemu"
    # (devdocs/dev/track-t.md), so this deepens that meaning rather than
    # changing it: the native corpus subjects — real programs, the densest
    # signal there is — used to appear ONLY in `full`, behind twelve cross
    # targets. Depth therefore cost breadth's price, and got run at breadth's
    # cadence.
    #
    # NilPy is tier 1 deliberately, not an afterthought: it is a first-class
    # frontend whose bugs cluster (one fix routinely uncovers the next), so a
    # full native NilPy run pays for itself on nearly every cycle.
    #
    # And a byte-identical self-host proves only that the compiler reproduces
    # itself through the paths IT exercises. A codegen bug in a construct
    # compiler.pas never uses is invisible to that gate forever — which is the
    # whole reason a heavier native tier is worth running past a green pin.
    "limited": [
        "test-smoke",          # test-quick + self-host byte-identity chain
        "test-core", "test-threads", "test-asm", "test-debug-g",
        "test-nilpy", "test-uforth",
        "lib-fpc-clean",
        "test-c-conformance",
        # The mixed-link ABI gate: gcc compiles main, pxx compiles the object,
        # they are linked and the struct fields are read across the boundary in
        # BOTH directions. It is the only job here that can judge a calling
        # convention or a struct layout at all -- every other C subject is pxx on
        # both sides, and a self-consistent pair agrees by construction. Skips a
        # target whose gcc multilib is absent; RED if every target skips.
        # NOT native: it forks gcc six times, and native is what dev boxes gate on.
        "test-c-abi-mixed-link",
        # The same shape with the subject swapped: the PASCAL frontend judged
        # against gcc across a real link. Three answers, not two -- the two pxx
        # columns come from one compiler and would agree by construction.
        "test-record-abi-mixed-link",
        # NOT test-float-determinism: it drives examples/mandelbrot through
        # tools/run_target.sh, so it classes `qemu` and would break the one
        # property `limited` promises — that a box with no qemu can run it.
        # It stays in full.
        "test-emit-obj",
        # the real-program corpus, native only — the cross variants stay in full
        "test-lua", "test-cjson", "test-zlib",
        # quickjs: ~90k lines of real C, the largest program the C frontend
        # compiles and runs. It was in NO tier until 2026-09-25: it failed to
        # build on crtl's missing tm_gmtoff until f82b42a21 and no tier
        # reported it. SKIPs without
        # library_candidates/quickjs.
        "test-quickjs",
        # The only two rungs in the matrix that compile real third-party OBJECT
        # PASCAL (fgl.pp from FPC's own RTL; fcl-json's 203-case fpcunit suite).
        # Enrolled 2026-08-26 (task-t-enrol-the-fgl-corpus-rung), and the reason
        # is the enrolment gap itself: test-fgl lived inside test-core guarded on
        # /usr/share/fpcsrc — absent from every box here — so it printed
        # `SKIP (no fpcsrc)` and PASSED for its entire life without running once,
        # and test-fpjson was in NO tier, landed at 203/203, and had rotted to
        # not-compiling by the first hand-run since. An unenrolled check asserts
        # nothing while reporting success; that is the failure being fixed here,
        # not the wiring.  Both self-skip on a box without their tree, which is
        # why CORPUS_EXPECTED gains fpc-rtl/fcl-json in the same change — a
        # silent skip is how this class of hole reappears.
        #
        # test-fgl only. test-fpjson is FULL-ONLY, and deliberately: it builds
        # with $(PXX_STABLE), so enrolling it here would make `limited` the
        # first tier below `full` to carry a pin-built job -- and "quick,
        # native and limited are pin-free, so a pin taken during one of those
        # runs cannot corrupt its verdict" is a property other lanes now plan
        # their pins around. It is worth more than running fpjson twice as
        # often, and `full` cycles ~40min anyway. The devtest below pins the
        # counts, which is how this was caught: the guard went red on the same
        # change that wrote the property down.
        "test-fgl",
        "test-sqlite-threads-x86_64",
        # T's own guards (tools/*devtest*.py, ~30s). They were in no target at
        # all, so nothing ran them and five had rotted into failure on master
        # while still looking like coverage
        # (chore-t-five-tool-devtests-are-broken-on-master-and-nothing-runs-them).
        # limited+full, NOT native, for the same reason test-nilpy and
        # test-uforth sit here: native is the tier dev boxes gate their pushes
        # on, and these protect the HARNESS rather than the product — so they
        # must not buy their coverage with the one number T must not inflate.
        "tools-devtest", "tools-devtest-sh",
    ],
    # TIER 2 — everything in tier 1, PLUS platform breadth under qemu. An order
    # of magnitude slower, so it runs less often; a cross-only red is an
    # ordinary ticket, while a tier-1 red is what the tracks are building on.
    "full": [
        "test-smoke",
        # The self-compile differential across -O levels. FULL, not native, on
        # cost: ~200s measured (4x ~23s builds, then each stage compiling
        # compiler.pas plus four dense test programs). Against native's ~350s
        # wall that is ~10% of the tier's core-seconds for one job; against
        # full's ~12,300 cpu-sec it is 1.6%. A differential thinned to fit a
        # faster tier would be worse than one that runs less often -- the weak
        # version also discharges the urge to look.
        #
        # It closes the hole CLAUDE.md names in its own claims section: the
        # self-host fixedpoint proves the compiler reproduces itself at ONE
        # optimisation level, and a -O0-only self-compile failure passed the
        # entire gate on 2026-08-19 and was found by a benchmark. Its value
        # grows as Track O ramps up: compiler.pas is the densest program we can
        # run the optimizer over, and if -O0 and -O3 builds disagree about the
        # bytes they emit, that is an optimizer bug wherever it lives.
        "test-selfcompile-odiff",
        # Track B's ENTIRE gate: 166 jobs of RTL smoke, PAL-cross under qemu and
        # ESP object emission that used to run only when a B agent typed
        # `make lib-test` (task-t-enroll-libtest-demos-watcher, ENROLLED
        # 2026-08-14). COMPILE_RE knows the pinned compiler so this splits into
        # 166 attributed jobs instead of one opaque blob, CORPUS_ROOTS skips the
        # two that need an unfetched external/synapse, and
        # report_pin_identity() prints which pin they built with.
        #
        # READ A lib-test RED TWICE. These build with $(PXX_STABLE) -- the
        # PINNED binary -- not HEAD, so unlike every other target here a red has
        # two causes: (a) a lib/examples change broke it, an ordinary Track B
        # regression, or (b) the pin is stale relative to lib/'s expectations,
        # which is a Track A "re-pin needed" signal and not a Track B bug at
        # all. That is the esptimer case that filed the ticket. The pin identity
        # on the banner is what tells them apart; a red that appears with no
        # lib/ commit near it is (b).
        #
        # Held out of the tier until 2026-08-14 by exactly one thing:
        # bug-b-cstring-batch-gcc-oracle-does-not-build-on-gcc-14 (now fixed --
        # the recipe checks gcc's exit status and SKIPs a broken oracle instead
        # of blaming pxx for "differs from gcc").
        "lib-test",
        "test-core", "test-threads", "test-asm", "test-debug-g",
        "test-nilpy", "test-uforth",
        "lib-fpc-clean",
        "test-c-conformance",
        # The mixed-link ABI gate: gcc compiles main, pxx compiles the object,
        # they are linked and the struct fields are read across the boundary in
        # BOTH directions. It is the only job here that can judge a calling
        # convention or a struct layout at all -- every other C subject is pxx on
        # both sides, and a self-consistent pair agrees by construction. Skips a
        # target whose gcc multilib is absent; RED if every target skips.
        # NOT native: it forks gcc six times, and native is what dev boxes gate on.
        "test-c-abi-mixed-link",
        # The same shape with the subject swapped: the PASCAL frontend judged
        # against gcc across a real link. Three answers, not two -- the two pxx
        # columns come from one compiler and would agree by construction.
        "test-record-abi-mixed-link",
        "test-float-determinism", "test-emit-obj",
        # THREE CROSS-TARGET GATES THAT WERE IN NO TIER AT ALL until 2026-09-07,
        # each written BECAUSE a whole defect class is invisible on the 64-bit
        # dev host, and each therefore run only when somebody typed it. Same
        # enrolment hole test-nilpy and test-uforth were in, twice documented in
        # comments above and recurring anyway -- a comment is not a check
        # (bug-t-25-of-56-make-test-targets-are-reachable-from-no-tier).
        #
        # FULL, not limited: two of them run qemu, and `limited` promises a box
        # without qemu can run it. The layout one is compile-only and could sit
        # in limited; kept beside its siblings because the three answer one
        # question -- does an aggregate mean the same thing on every target --
        # and splitting them puts half the answer on a different cadence.
        "test-record-layout-cross-frontend",     # one aggregate, three frontends, per target
        "test-record-equality-cross-target",     # `=`/`<>` on records, five targets, one expected block
        "test-skeleton-frontends-cross-target",  # nine skeleton drivers x four cross targets
        # Same question one level down: does a LANGUAGE RULE mean the same thing
        # on every target. The management-operator desugar is in the parser and
        # shared by every backend, which is exactly what makes a native green
        # read as a cleared target -- the synthesised loop lowers an AN_INDEX
        # over an AN_FIELD base and the element stride is a per-target size.
        "test-mgmt-operators-cross-target",      # Initialize/Finalize through an array field, five targets
        "test-i386", "test-aarch64", "test-arm32", "test-riscv32",
        # XTENSA — full only, and it could not have gone anywhere else. It
        # drives tools/run_target.sh, so it classes `qemu`, and `limited`'s one
        # promise is that a box without qemu can run it; `native` says so in its
        # own comment. Enrolled 2026-08-30, the day after the target existed at
        # all (feature-a-hosted-xtensa-so-qemu-xtensa-can-be-an-oracle) — before
        # that an xtensa binary spun in EmitExit's self-loop or faulted on its
        # first allocation, which is why three wrong-answer bugs lived in that
        # backend: nothing could run it, so every ticket ended "do not land this
        # on inspection".
        #
        # WHAT IS ENROLLED IS 55 OF 142 SOURCES, and the other 87 are a STATED
        # POPULATION, not a filter: 21 measured divergences
        # (bug-a-hosted-xtensa-diverges-from-the-oracle-on-21-cross-programs)
        # and 66 that do not compile yet. The target's own header names them and
        # cites the ticket; enrolling it here must not be read as "xtensa is
        # covered". A differential that hides its own failures is exactly how
        # xtensa got into this state, and the count is the honest headline:
        # 55/142, not GREEN.
        #
        # And a green here is green UNDER --xtensa-soft-mulhigh, which LABELS a
        # divergence from hardware rather than removing it (no qemu-xtensa core
        # implements MUL32HIGH). Arithmetic questions — the two tickets that
        # motivated the oracle — are what this target still cannot answer.
        "test-xtensa",
        # THE ESP BARE-METAL SUITES, in no tier until 2026-09-18 -- every ESP
        # size and correctness number was a hand measurement nothing defended.
        # ~30 UART-output diffs against the x86-64 oracle, both chips
        # (esp32c3 = riscv32, esp32s3 = xtensa Call0), under Espressif's
        # qemu-system fork. The first time anyone ran test-esp-bare it caught a
        # profile-wide defect (no program declaring a class could build for
        # --esp-profile=bare). A box without the fork SKIPS these with a
        # hole-counted reason (apply_esp_skips) -- never a green: the recipes
        # would otherwise print "not installed" per row and pass.
        # bug-t-the-esp-bare-suite-is-in-no-tier-so-nothing-ever-runs-it
        "test-esp-bare", "test-esp-softfloat",
        # the 220-program c-testsuite battery per cross target, + lua on all
        # four: this matrix found 3 real backend gaps on the day it landed,
        # so the watcher should be the one running it (Track C asked for it in
        # feature-testmgr-enroll-c-cross-conformance)
        "test-c-conformance-i386", "test-c-conformance-aarch64",
        "test-c-conformance-arm32", "test-c-conformance-riscv32",
        # arguments to glibc on i386 and arm32 under qemu; in no tier until
        # 2027-01-02, so its compile error went unseen
        "test-c-abi-glibc-oracle",
        "test-lua-cross",
        "test-lua", "test-cjson", "test-zlib", "test-quickjs",
        # see the note in `limited`; fpjson is full-only because it is
        # pin-built and `limited` is kept pin-free on purpose
        "test-fgl", "test-fpjson",
        "test-sqlite-threads-x86_64", "test-sqlite-threads-i386",
        "test-sqlite-threads-aarch64", "test-sqlite-threads-arm32",
        "tools-devtest", "tools-devtest-sh",   # T's own guards; see the note in `limited`
    ],
    # slow: shards demoted OUT of the per-sha tiers because one job was setting
    # the whole tier's wall. Disjoint from the nesting chain, like `opt`, so a
    # full run neither contains nor evicts it. See SLOW_SHARDS.
    # test-esp-idf builds NINE real ESP-IDF projects (FreeRTOS, lwIP sockets,
    # DNS, FAT) and runs them under the qemu fork: one 41-line job whose wall
    # is tens of minutes, so it rides the idle tier rather than setting
    # `full`'s. Skipped with a reason where ESP-IDF or the fork is absent.
    "slow": ["test-uforth", "test-esp-idf"],
    # opt: O-level differential gate (feature-testmgr-opt-tier-and-benchmarks).
    # test-opt = hand-picked corpus + -O1/-O2 self-compile fixedpoints; on top,
    # generate() adds OPT_SHARDS optdiff.sh jobs sweeping EVERY test/*.pas|.c
    # at -O0 vs -O2/-O3 (stdout+rc must match). Idle watcher work, not `full`.
    "opt": ["test-opt"],
}

# The conformance battery (~220 programs behind one script) is a wall-time
# pole as a single job: fan it out with the script's --shard support.
CONFORMANCE_SHARDS = 6
# Same idea for the ~900-program optdiff sweep (tier opt).
OPT_SHARDS = 12
# A CONSTANT, deliberately not derived from os.cpu_count(). The shard index is
# part of the job name, and tstate is SHARED between hosts — a 12-core box
# publishing `optdiff#shard0/12` while a 4-core box publishes `optdiff#shard0/6`
# would make every cross-host comparison meaningless and manufacture NEW-RED /
# FIXED pairs on every handover.
#
# Raised 6 -> 12 on 2026-08-01. The opt tier was structurally capped at 6-way
# parallelism on a 12-core box: measured 1483s of work, wall 281s, and the wall
# EQUALLED the longest single shard (280.6s) — scheduling was already optimal,
# there was simply nothing else to run. Twelve shards halve the critical path.
#
# Changing this reshuffles every program's shard (unavoidable for any pure
# function of the name), which renames jobs. Done while the matrix was 100%
# green, so no red migrated and no phantom NEW-RED/FIXED pair was produced.
# Do the same next time.

# ---------------------------------------------------------- cost classes ---
# est_mem: bytes we expect the job to occupy at peak.  timeout: seconds at
# scale 1.0 on the reference box; multiplied by the calibration factor at
# startup.
#
# MEASURED, NOT GUESSED (feature-t-est-mem-from-measurement). The previous
# table was estimated from the ELF header, and pascal26 RESERVES ~151 MB of
# bss — a reservation is not residency, only touched pages land in RSS, so
# every entry was wrong in the same direction. Derived 2026-08-13 from 891
# jobs the runner actually measured (`peak_rss`, a /proc sweep over the job's
# whole session, so it counts make + compiler + the test together):
#
#   class         n    median   p99    max      was      now
#   unit        749     49 MB   83 MB  355 MB   700 MB   550 MB
#   qemu         25     25 MB   48 MB   48 MB   800 MB   256 MB
#   selfhost     21    167 MB  328 MB  328 MB  1200 MB   500 MB
#   corpus       48    199 MB  257 MB  257 MB  1400 MB   400 MB
#   conformance  36     30 MB   36 MB   36 MB  1000 MB   256 MB
#   opt          12     54 MB  517 MB  517 MB   700 MB   800 MB
#
# Rule: max(observed_max * 1.5, MIN_EST_MEM). Max rather than mean, and 1.5x
# on top, because the two errors are not symmetric — under-packing wastes a
# box, under-ESTIMATING invites the OOM killer into a run that then reports
# fake reds. `opt` went UP: it was the one class whose guess was nearly right,
# and 517 MB observed against a 700 MB estimate is not the margin it looks
# like. MIN_EST_MEM keeps a thin sample (qemu n=25, opt n=12) from collapsing
# the estimate to something a single unmeasured heavy job could blow past.
#
# x86_64 only. The ticket's arm32 prediction (ILP32, so pointer-heavy
# structures get cheaper) stays unmeasured — confirm on hardware before
# trusting a small-box admission decision to it.
#
# The table is self-correcting: any job whose measured peak exceeds its class
# estimate is reported at the end of the run (see the est_mem accuracy line),
# because that is both the OOM warning and exactly the datum needed to fix
# the row.
MIN_EST_MEM = 256 << 20
CLASSES = {
    "unit":        {"est_mem": 550 << 20,  "timeout": 90},
    "qemu":        {"est_mem": 256 << 20,  "timeout": 240},
    # 782 = the 521 MB the three compiler.pas self-compiles actually peaked at
    # on 2026-08-27, * 1.5, which is what mem_estimate_report() tells you to do
    # when it catches a breach. The old 500 was under the real figure, so every
    # FIRST run of a new selfhost job — before metrics exist for it — was
    # admitted on a promise the box did not have to keep.
    "selfhost":    {"est_mem": 782 << 20,  "timeout": 600},
    "corpus":      {"est_mem": 400 << 20,  "timeout": 1200},
    "conformance": {"est_mem": 256 << 20,  "timeout": 1200},
    # test-esp-idf: nine real ESP-IDF project builds plus qemu runs, one job.
    # 1800 = a COLD build (every examples/esp32/*/build created during the run)
    # measured at 524s on plexus 2026-09-18 while sharing the box with the bare
    # suite, x~3.4. est_mem is NOT measured as an aggregate: /usr/bin/time saw a
    # 168 MB largest process, but ninja runs gcc in parallel, so 2 GiB is an
    # upper guess for mem_estimate_report() to correct on its first real run.
    # Under `qemu` (240s) this job would be killed and published as a RED.
    # bug-t-the-esp-bare-suite-is-in-no-tier-so-nothing-ever-runs-it
    "esp-idf":     {"est_mem": 2048 << 20, "timeout": 1800},
    # 1934 = the 1289 MB optdiff#shard0/12 actually peaked at on 2026-09-01,
    # * 1.5, which is what mem_estimate_report() tells you to do when it catches
    # a breach — and it caught this one on a COLD START, with no learned metric
    # to admit the job on instead. The old 800 was under the real figure, so the
    # scheduler was letting opt shards in on a promise the box did not have to
    # keep. The peak moved because the shards now BUILD the threading programs
    # they used to count as skips.
    "opt":         {"est_mem": 1934 << 20, "timeout": 900},
    # T's own guard sweep: one recipe that runs ~130 devtest scripts in series.
    # Small (peak RSS 37 MB measured), but nowhere near unit-sized in TIME.
    # 600 = the 207s a full green pass took on plexus on 2026-09-01, tripled,
    # the same headroom the selfhost row uses.
    #
    # IT FIT IN 90s ONLY WHILE IT WAS RED, and that is the reason this class
    # exists rather than a bumped number. The runner counts failures and keeps
    # going, so a red suite finishes in whatever time it takes -- but the job
    # had been red for long enough that nobody had measured a GREEN pass, and
    # the hour the last failing guard was fixed the job went from RED to
    # TIMEOUT. A budget calibrated against a broken run is a budget that
    # punishes the fix.
    "guards":      {"est_mem": 550 << 20,  "timeout": 600},
    # ...AND THE SAME SENTENCE AGAIN, WITH "BROKEN" REPLACED BY "UNLOADED".
    # The note above says a budget calibrated against a broken run punishes the
    # fix. 600 was calibrated against a run that was green but IDLE -- 207s on
    # plexus, tripled -- and on 2026-09-06, the evening the last of its four
    # failing guards was fixed, `tools-devtest#00` completed for the first time
    # ever and then TIMED OUT INSIDE THE TIER AT 600.1s AGAINST 600, at load
    # 13.8 on 24 cores with 19 usable, inside a 4447-job full run. A tenth of a
    # second. The job is most likely to time out precisely when it runs inside
    # the tier that matters, because that tier is what creates the contention.
    #
    # WHY THE SCALE MACHINERY DOES NOT COVER THIS, and it is the reason a bigger
    # number is the honest fix rather than a lazy one. calibrate() times a probe
    # ONCE, before the run, and every budget is `cls_to * scale` for the whole
    # run. On seven that probe reads native 0.48 / emulated 0.89, so
    # scale = max(1.0, ...) = 1.0, THE FLOOR: seven gets no inflation at all.
    # The scale is a true measurement of the box's IDLE speed being used as a
    # statement about the conditions a job will run under -- and the run itself
    # destroys those conditions. Its own docstring scopes it to weak hardware,
    # never to a busy box.
    #
    # 1200 IS SIZED TO OBTAIN A COMPLETING OBSERVATION, NOT AS A CLAIM ABOUT
    # WHAT THE JOB NEEDS, and the distinction is the whole point. 600.1s is a
    # CENSORED reading -- the job was killed, so the only thing it establishes
    # is a lower bound, and the contention factor is >= 600.1/354.5 = 1.69 with
    # no upper bound in evidence. Nobody can calibrate a budget from a run that
    # did not finish, which is exactly the trap the 600 fell into: `n:0, esc:1`
    # means this job has still never completed under tier load, so
    # unproven_budget() cannot help it either -- its one escalation was spent
    # before this class existed. 1200 = 354.5 x 3.4 (the measured COMPLETING
    # run, quiet plexus, 149 scripts, 2026-09-06) and 2x the censored bound.
    # Under the 1800s ceiling (MAX_JOB_DEADLINE_FRAC x DEFAULT_DEADLINE).
    # WHEN A COMPLETING TIER OBSERVATION EXISTS, DERIVE THE NUMBER FROM IT AND
    # SAY SO HERE -- that is the measurement this entry is buying.
    #
    # AND IT WILL GO STALE, BY DESIGN OF THE THING IT MEASURES. This is a
    # growing sequential sweep and everyone is encouraged to add to it: 207s
    # over ~130 scripts on 2026-09-01, 354.5s over 149 on 2026-09-06. That is
    # 1.71x in five days against 1.15x more scripts, so the scripts are getting
    # heavier faster than they are getting more numerous, and no constant
    # survives that. The fix for the TREND is to shard the sweep the way
    # conformance is sharded; see
    # bug-t-tools-devtest-is-a-growing-sequential-sweep-behind-one-budget.
    #
    # SEPARATE FROM `guards` ON THE GLOB, not on the target name, for the reason
    # the classifier's own comment gives -- and so `tools-devtest-sh#00` (24.2s
    # in the same tier) keeps a 600s budget instead of inheriting a 50x slack it
    # has no use for. A future third sweep falls through to `guards` and is
    # classed conservatively before anyone notices, which is the property that
    # comment exists to protect.
    "guards-py":   {"est_mem": 550 << 20,  "timeout": 1200},
}
# Runtime-nondeterministic classes: they RUN a program whose scheduling/socket/
# thread timing can flake under a loaded full-matrix run (asyncecho = qemu,
# sqlite-threads = qemu, optdiff = opt, threaded sqlite/lua = corpus, sharded
# conformance = conformance).  A single transient nonzero exit or timeout in
# these is NOT a regression — it produces a 0-in-range false NEW-RED in tstate
# that self-clears next tick.  So re-run a FAILED job in these classes before
# calling it RED (the bench path already does this for lost samples via
# BENCH_EXTRA_TRIES).  Deterministic classes — `unit` (build+run of a fixed
# program) and `selfhost` (build + byte-identical fixedpoint, where a flake is a
# genuine nondeterminism bug to reseed, not retry) — stay SINGLE-SHOT.  A real
# red fails every attempt, so confirm-retry never hides one; it only costs
# re-runs on the already-failing minority.  See
# bug-t-flaky-async-multithreaded-tests-false-newred.
RUN_RETRY_CLASSES = frozenset({"qemu", "corpus", "conformance", "opt"})
RUN_RETRY_TRIES = 3      # total attempts before a fail/timeout is final
# Failure signatures that are retriable in ANY class, including the single-shot
# ones above.  Scoped to signatures that provably say nothing about the binary's
# CONTENTS, so this cannot mask what single-shot exists to catch.
#
# ETXTBSY: the kernel refuses to exec a file some process still holds open for
# writing (classic mechanism: A opens the binary for writing, B forks and
# inherits the fd, A closes but B still holds it).  Observed 2026-08-02 on
# test-core@1 and again on test-smoke, both times AFTER the compile reported
# `ok:` — nothing was miscompiled, and the same job passes on re-run.  A real
# fixedpoint mismatch or genuine nondeterminism fails EVERY attempt, so a
# signature-scoped retry cannot hide one; a blanket selfhost retry would, which
# is why that stays forbidden.  Root cause belongs in the recipe (write under a
# temp name and rename into place, atomic on one filesystem) —
# bug-t-etxtbsy-race-reds-single-shot-selfhost-jobs.
RUN_RETRY_SIGNATURES = ("Text file busy", "ETXTBSY")
RUN_RETRY_SIG_TAIL = 8192   # bytes of the log tail to scan for a signature
# ---- co-tenancy: another testmgr, from another CLONE, on the same box -------
# The run lock is per-repo (.testmgr/run.lock), so it cannot see a run in a
# different checkout — and the watcher daemon lives in its own dedicated clone
# by design. Two testmgrs then each size their parallelism to the WHOLE box and
# together oversubscribe it ~2x. The jobs that lose are the long ones, and they
# lose by being KILLED, not by answering wrongly: the tell is `Terminated` in
# the log with the compile line reading `ok:`.
#
# That killed a 111.5s test-core job at e584d7b4 and published it as NEW-RED.
# The job passes standalone and the dev session's own run at the same tree
# called it "flaky (recovered on retry)" — the same job, two verdicts, decided
# by who else was on the box. Worse, the job was
# test_interface_mainbody_ascast_temp: the as-cast temp lifetime landmine is a
# REAL known bug, so a false red there reads exactly like it resurfacing and
# pulls a dev session into a full investigation.
# bug-t-watcher-dev-contention-false-newred.
#
# A kill under co-tenancy says nothing about the binary's CONTENTS — the same
# reasoning that makes the ETXTBSY signature safe to retry in single-shot
# classes — so it is retried in ANY class, but ONLY while a peer is actually
# present. On an idle box every one of these paths is a no-op and single-shot
# stays single-shot.
PEER_POLL_PERIOD = 15.0     # seconds between /proc scans for co-tenant runs
PEER_TIME_FACTOR = 2.0      # two runs sizing to the whole box ~halve our share
# A PXXFLAGS build is a different, slower program than the one CLASSES was
# calibrated against; see effective_timeout for the measurement.
INSTRUMENTED_TIME_FACTOR = 3.0
CONTENTION_SIGNALS = (signal.SIGTERM, signal.SIGKILL, signal.SIGHUP)

# The DURATION discriminator, for a kill we never saw. `timeout N` written
# inside a make recipe kills its child, the recipe returns an ordinary nonzero,
# and make reports `Error 1`: from here it is a job that FAILED, never a job
# that ran out of time, so every mechanism above is structurally blind to it --
# `effective_timeout` stretches a budget the recipe does not consult, and
# CONTENTION_SIGNALS only covers a signal WE observed. See
# _inner_timeout_shaped(); ten such ceilings are hardcoded in the Makefile and
# not one of them propagates `timeout`'s exit 124.
#
# How many times its learned duration a FAILED job must have run before the
# failure is read as duration-shaped rather than value-shaped. Generous on
# purpose: these ceilings sit far above normal runtime (test-uforth's corpus
# arms learn tens of seconds against a 180s one), so a real inner kill
# overshoots by a lot, while a job that failed on a wrong VALUE is not
# stretched at all.
INNER_TIMEOUT_RATIO = 3.0
# ...and the floor beneath it, because a ratio is not evidence at every scale.
# On a job that normally takes 0.2s, 3x is 0.6s -- scheduler noise. Only a job
# with a real duration can carry a duration signal at all.
INNER_TIMEOUT_FLOOR = 20.0
# tiers that carry the FPC cold-start canary (advisory; see fpc_canary_job).
# Not "quick": that is the inner loop and an FPC compile of compiler.pas is a
# whole build, not an inner-loop cost.
FPC_CANARY_TIERS = ("native", "limited", "full")
# Tiers carrying the self-host fixedpoint GATE (~20s: two compiler builds).
# The SIZE CANARY: the code/data/bss floor of an empty image, per bare profile.
#
# native+limited+full, and NOT quick only because quick is the inner loop. It
# costs ~1.06s measured — five empty-program compiles, no emulation, no corpus —
# and its whole value is naming the COMMIT that grew the image. A full-tier-only
# cadence would blur that across a day of them, which is how the thing it
# watches drifted 2x over four MONTHS with no test failing: an empty ESP32 bare
# image went from ~26 KB code / ~70 KB bss to 50,528 / 103,692, and it surfaced
# only because a docs page quoted the old figure and someone re-measured.
# bug-a-the-esp32-bare-image-doubled-in-code-and-grew-half-again-in-bss.
SIZE_CANARY_TIERS = ("native", "limited", "full")

# Not "quick": that is the inner loop, and this is a bootstrap chain. It is NOT
# advisory — byte-identical self-host is the gate the stable binary rests on.
SELFHOST_GATE_TIERS = ("native", "limited", "full")
# Tiers carrying the FPC-testsuite Pascal conformance battery
# (task-t-enroll-pascal-conformance-tier). `full` only: ~550 programs is
# breadth, not an inner-loop cost, and it is the Pascal analog of
# test-c-conformance which already sits in limited+full.
#
# x86-64 NATIVE ONLY, and that is a decision, not an omission. The user, 2026-08-14:
# "Our compliance test just goes to PC platforms, and preferably only 64-bit. We
# are not going into historic compliance — that just doesn't make sense." FPC
# supports the ESP32 family, so its suite carries a truckload of target
# {$ifdef}s; chasing those would mean conforming to FPC's EMBEDDED decisions
# rather than to Pascal. So do NOT add -i386/-aarch64/-arm32/-riscv32 shards the
# way test-c-conformance has them — that mirroring would look like consistency
# and would be the wrong call. The suite tests the frontend; the backends are
# covered by the cross targets already in this tier.
# `demos` rides with the other breadth work, never the inner loop: it builds
# every example in the tree against the pin.
DEMOS_TIERS = ("full",)
PASCAL_CONFORMANCE_TIERS = ("full",)
PASCAL_CONFORMANCE_TARGET = "test-pascal-conformance"
# The suite dir is named EXPLICITLY in the job line rather than left to the
# script's default, so CORPUS_RE sees `library_candidates/fpc-testsuite` and the
# job self-skips (loudly, via corpus_warning) on a box that has not fetched it.
# The script would otherwise print its own SKIP and exit 0 — a silent green for
# 550 programs that never ran, which is exactly the c-testsuite failure mode
# CORPUS_ROOTS exists to prevent.
PASCAL_CONFORMANCE_SUITE = "library_candidates/fpc-testsuite/tests/test"
# The job whose red aborts the tier and publishes immediately (see Manager.run).
SELFHOST_GATE_TARGET = "selfhost-fixedpoint"
FPC_CANARY_TARGET = "fpc-bootstrap"
MEM_FLOOR = 1500 << 20          # never admit below this MemAvailable
SWAP_FLOOR = 1000 << 20         # never admit with less free swap than this...
SWAP_FLOOR_FRAC = 0.10          # ...but never demand more than this much of SwapTotal
PSI_ADMIT = 20.0                # never admit above this memory PSI (some avg10)
PSI_QUIET = 1.0                 # below this the box is demonstrably not stalling
SWAP_GATE_AVAIL = 3 * MEM_FLOOR  # ...and with this much MemAvailable, free swap
                                # is stale desktop pages, not memory pressure
PSI_KILL = 45.0                 # kill+requeue the newest job above this PSI
SCOPE_MAX_FRAC = 0.60           # cgroup MemoryMax = this * MemTotal ...
SCOPE_MIN_ABS = 8 << 30         # ... with 8G as a FLOOR, not a ceiling.
# This was `min(8G, frac*MemTotal)`, i.e. 8G was an absolute CEILING. On borg
# (15G) that was indistinguishable from the fraction, so it never showed. On
# xeon (60G) it capped the run at 8G — 13% of the box — while the fraction
# would have allowed 36G, and the 13 heaviest jobs alone sum to ~15.5G. The
# consequence is not slowness but a mystery red: the kernel OOM-kills a job
# INSIDE our own cgroup while 54G sits free, and a killed job looks like a
# failed one. The fraction already does the "don't be greedy" job the absolute
# was there for; the absolute now only protects small boxes from too tight a
# budget, and never exceeds 75% of RAM on one.
SCOPE_SWAP_MAX = 1 << 30
PROBE_REF = 0.35                # seconds: hello.pas compile on reference box
TICK = 0.5

# ------------------------------------------------------- learned metrics ---
# Per-job EWMA of duration (calibration-normalized), peak session RSS and cpu
# cores actually used, learned across runs on THIS box (host-specific, so
# gitignored).  Replaces the coarse per-class guesses for admission, launch
# order and hang detection once a job has been seen enough times.
METRICS_PATH = os.path.join(REPO, ".testmgr", "metrics.json")
METRICS_MIN_RUNS = 2            # trust a job's metrics from its Nth pass
METRICS_ALPHA = 0.4             # EWMA weight of the newest observation
# A job whose own measured duration has grown PAST its class budget gets that
# duration x this, instead of a budget it cannot finish inside.  See the
# outgrown-class note in Manager.__init__ for why the class figure alone is
# not safe to keep as a ceiling.
OUTGROWN_MARGIN = 2.0

# How many times a job that has NEVER earned trusted metrics on this box may
# have its budget raised from its own observed duration before the harness
# stops offering. Exactly one, and the number is what makes the offer safe.
#
# The gate above (n >= METRICS_MIN_RUNS) is what stops a HANG from ratcheting
# its own budget: learn_timeout() records "it ran at least this long" on every
# timeout, and if that fed the budget unconditionally a hung job would be
# killed at the budget, raised from the kill, killed at the bigger budget,
# forever -- test_c_gtk_call.pas climbed 90s -> 2902s -> 3522s exactly that way.
#
# But the same gate is a BOOTSTRAPPING TRAP for a job that is merely slow on
# this host: it can only reach n >= 2 by passing, it can only pass with a
# bigger budget, and the raise that would give it one is written on every
# timeout and read on none. Three jobs on `seven` sit there permanently,
# entering new_red on every full tier and filing cascades naming commits they
# cannot have been caused by (rejected/regression-cascade-154d1aa3fba6).
#
# Nothing in the stored data tells a slow box from a hung job on a first
# encounter, and that fork is why the ticket asked rather than patched. The
# resolution is not to distinguish them -- it is to make the distinction not
# matter. ONE raise cannot ratchet: the slow job passes and starts earning real
# metrics, the hung job is killed at the second budget, the counter is spent,
# and the budget reverts to the class figure permanently. The cost of being
# wrong is one class-length run, once, and it is named in the report both
# times.
UNPROVEN_ESCALATIONS = 1


def unproven_budget(m, cls_budget):
    """The one-off budget a job with no trusted metrics may have, or None.

    `m` is its stored metric (possibly None), `cls_budget` the already-scaled
    class figure. Returns a number only when all three hold: the job has an
    observed duration, it has not spent its grant, and the raise would actually
    give it more room than the class figure already does. Otherwise None, which
    means "class budget", i.e. today's behaviour.

    A function rather than three lines inline because it is the RULE, and the
    rule is the thing worth testing: everything around it in Manager.__init__
    needs a whole run to reach.
    """
    if not m or not m.get("dur"):
        return None
    if int(m.get("n") or 0) >= METRICS_MIN_RUNS:
        return None                      # trusted: the main path owns it
    if int(m.get("esc") or 0) >= UNPROVEN_ESCALATIONS:
        return None                      # grant spent; class figure, forever
    want = m["dur"] * OUTGROWN_MARGIN
    return want if want > cls_budget else None

# No per-job budget may exceed this fraction of the run's GLOBAL deadline.
#
# The outgrown-class path above raises a budget to fit a job that got slower.
# Nothing bounded the result, so a job could be handed a budget LARGER than the
# whole run is allowed to take -- and then be honoured. Measured on plexus,
# 2026-08-25: test_c_gtk_call.pas held dur=3522s against a 3600s deadline, was
# given 7045s, and every native tier from 08-22 onward spent its full hour on
# that one job and published a contentless red. 34 runs, three days, no verdict
# for the fleet.
#
# A budget past the deadline is not a budget, it is a promise the run cannot
# keep: the job cannot pass, and the ONLY thing the extra time buys is the loss
# of every other job's verdict. Half the deadline leaves the rest of the run
# room to finish and still lets one genuinely long job run longer than any
# other. The job then dies as a TIMEOUT -- a red with a reason, attributable and
# bisectable -- instead of as the global teardown, which is a red with nothing
# in it.
MAX_JOB_DEADLINE_FRAC = 0.5

# The global deadline is a WALL-CLOCK budget, so it has to move when we
# deliberately take cores away.
#
# Measured 2026-08-25: the newest full tier on this host reports wall=3600.3s
# against the 3600s default -- i.e. it did not finish, it was torn down, and the
# RED it published is the contentless kind. That was on the WHOLE box. This box
# then became a workstation and the watcher was capped at 6 of 12 cores, which
# roughly doubles the wall of the same work: the matrix is ~24000 cpu-seconds,
# so even packed perfectly it needs ~67 minutes at 6 cores and cannot fit an
# hour at any packing.
#
# A deadline the run provably cannot meet does not protect anything -- it just
# converts every breadth run into a teardown at the same minute. So the default
# scales with the throttle: half the cores, twice the wall. An explicit
# --deadline is never touched, and the per-job ceiling above is a FRACTION of
# this number, so it follows automatically.
DEFAULT_DEADLINE = 3600.0

# Exit code for "the clock ran out", distinct from 1 (something failed) and 130
# (SIGINT). 124 is what timeout(1) uses, so it reads correctly to a human and to
# any shell wrapper that already knows the convention.
TIMEOUT_RC = 124


def verdict_for(rc, invalid=False):
    """The run's verdict label from its exit code.

    TIMEOUT is NOT a flavour of RED and must never collapse into one. A red is a
    claim about the SOURCES; a timeout is a statement about this run's clock,
    and the jobs it never reached are unknown rather than broken. Collapsing the
    two published `verdict: RED` with an empty finding list for three days in
    August 2026, which reads to every consumer — --status, the fleet, the
    revert rule — as a persistent regression nobody can locate.
    """
    if invalid:
        return "INVALID"
    return {0: "GREEN", TIMEOUT_RC: "TIMEOUT", 130: "INTERRUPTED"}.get(rc, "RED")


def scaled_deadline(explicit, nproc, budget):
    """The run's global wall-clock budget, given the cores it may actually use.

    An explicit --deadline is returned untouched: the caller said a number and
    means it. Otherwise the default is stretched by exactly the factor the
    throttle shrinks throughput by -- 6 of 12 cores doubles it. Never shrinks
    below the default, because an unthrottled run is the case it was tuned for.
    """
    if explicit is not None:
        return float(explicit)
    ncpu = float(nproc or 1)
    have = float(budget) if budget else ncpu
    return DEFAULT_DEADLINE * max(1.0, ncpu / max(0.1, have))


def metrics_key(job):
    """Identity of a job's learned metrics ACROSS commits.

    job.sel, never job.name -- for the same reason twatch's job_key() exists:
    `test-core#120` is a POSITIONAL index into the target's recipe lines, so
    inserting one test renumbers every job after it. Keyed positionally, the
    EWMA silently blends measurements from whatever different tests have
    occupied that slot over time.

    Observed 2026-07-20: test-core#120 (a 36-line interface test whose binary
    is 36 KB) carried dur=88.65s / mem=6.77GB over n=861 -- inherited from
    heavier tests that previously held slot #120. The scheduler then refused
    to admit it (avail - est_mem fell under MEM_FLOOR), starved, and forced
    the whole run through serially in degraded mode.
    """
    return job.sel or job.name


METRICS_VERSION = 2             # 2: keyed by job.sel, not recipe position
METRICS_VERSION_KEY = "_version"


def _positional(k):
    """Legacy key: `<target>#<digits>`, i.e. keyed by recipe position."""
    _, _, tail = k.rpartition("#")
    return tail.isdigit()


def load_metrics():
    try:
        with open(METRICS_PATH) as f:
            m = json.load(f)
    except (OSError, ValueError):
        return {}
    if m.pop(METRICS_VERSION_KEY, 1) >= METRICS_VERSION:
        return m
    # ONE-TIME migration off position-keyed metrics. Drop rather than convert:
    # a blended average cannot be attributed back to the tests that produced
    # it, so the data is unusable, not merely mis-keyed.
    #
    # Gated on the version marker, NOT on key shape, because shape alone
    # cannot tell the two cases apart: job_selector() legitimately falls back
    # to the positional name for jobs that compile no source (test-core#00,
    # lib-fpc-clean#00), so for THOSE jobs the positional key IS the stable
    # selector. Purging by shape every load deleted their metrics forever --
    # they could never reach METRICS_MIN_RUNS and were stuck on class
    # defaults, which is the churn this replaces.
    stale = [k for k in m if _positional(k)]
    for k in stale:
        del m[k]
    if stale:
        print("testmgr: migrated metrics to v%d — dropped %d position-keyed "
              "entries (re-learning per stable selector)"
              % (METRICS_VERSION, len(stale)), flush=True)
    return m


def save_metrics(m):
    os.makedirs(os.path.dirname(METRICS_PATH), exist_ok=True)
    tmp = METRICS_PATH + ".tmp"
    # stamp the schema version so the v1->v2 purge runs exactly once; without
    # it every load would re-purge and the position-keyed-by-design jobs
    # (test-core#00 et al) could never accumulate runs
    with open(tmp, "w") as f:
        json.dump(dict(m, **{METRICS_VERSION_KEY: METRICS_VERSION}), f,
                  indent=1, sort_keys=True)
    os.replace(tmp, METRICS_PATH)


LIVE_PATH = os.path.join(REPO, ".testmgr", "live.json")
LOCK_PATH = os.path.join(REPO, ".testmgr", "run.lock")
# How long the scheduler may make NO progress (nothing running, nothing
# admitted) before it forces a job through the memory gates. See admit_forced().
# Targets that build with $(PXX_STABLE) (the PIN) rather than HEAD. Used two
# ways: report_pin_identity() prints which pinned binary they will use, and
# Job.pin_built falls back to this list for a target whose recipe SHELLS OUT
# (`make demos`), where the pinned path is one level down in the Makefile and
# the regex would read the wrapper instead of the work.
# NOT the complete set of pin-built JOBS -- a recipe naming the pinned path
# directly is pin_built whatever its target is called (test-fpjson was, before
# it was listed here). Membership is sufficient, never necessary.
PIN_BUILT_TARGETS = ("lib-test", "demos", "test-fpjson")
STARVE_GRACE = 90.0


def report_pin_identity():
    """Print which PINNED binary the $(PXX_STABLE) jobs will use.

    lib-test builds with the pin, not HEAD, so a red there has two causes that
    route to DIFFERENT tracks: a lib/examples change broke it (Track B), or the
    pin is stale relative to what lib/ now expects (Track A, re-pin needed).
    The esptimer red this enrolment was filed for was the second kind, and it
    cost real time precisely because the report did not say which binary it had
    tested with. Printing the identity turns that from a re-derivation into a
    glance.
    """
    ver = pin_file("VERSION")
    sha = pin_file("last.sha256")
    if not (ver or sha):
        return
    sha = sha.split()[0][:16] if sha else "?"
    print("testmgr: pin=%s sha256=%s (lib-test and demos build with THIS, not HEAD)"
          % (ver or "?", sha), flush=True)
    return (ver or "?", sha)


def pin_identity():
    """The pin's (VERSION, sha256-prefix) right now, or None if there is none.

    Read TWICE per run -- at the start and at the end -- because $(PXX_STABLE)
    is a SYMLINK and `make pin` moves it. The compiler built from HEAD has been
    snapshotted and re-checked for a while; the pin, which is what lib-test
    actually builds with, was read once and announced. That asymmetry is the
    bug: one binary is guarded, the other is merely stated.
    """
    ver = pin_file("VERSION")
    sha = pin_file("last.sha256")
    if not (ver or sha):
        return None
    return (ver or "?", sha.split()[0][:16] if sha else "?")


def pin_file(name):
    try:
        with open(os.path.join(REPO, "stable_linux_amd64/default", name)) as f:
            return f.read().strip()
    except OSError:
        return ""


def report_mem_floor():
    """Say, at startup, whether this box can admit anything at all.

    MEM_FLOOR is an ABSOLUTE quantity on a machine whose memory is not, and
    admission is `avail - est_mem > MEM_FLOOR`. On a small box (the 512 MB arm32
    Pi proposed as a native oracle) that is unsatisfiable for every class —
    `400 MB - est_mem > 1500 MB` is false even at est_mem 0.

    Nothing errors. admit_ok() just returns False forever, the queue never
    drains, and admit_forced()'s starvation path pushes one job through every
    STARVE_GRACE seconds. So the box LOOKS like it is working while doing ~1
    job/90s, which is the same shape as the outages this track spent the month
    fixing: every liveness signal healthy, no useful work happening.

    The floor POLICY (make it relative? refuse to run at all?) is
    decide-t-mem-floor-policy-on-a-small-box — it needs a number measured on
    real small hardware, and arguably a call about what the fleet is for.
    This function is the half that is a bug regardless of that answer: the box
    should say so next to the banner, not be discovered 90 seconds at a time.
    """
    mi = meminfo()
    avail, total = mi.get("MemAvailable", 0), mi.get("MemTotal", 0)
    if not avail:
        return                                   # no /proc/meminfo: nothing to claim
    smallest = min(c["est_mem"] for c in CLASSES.values())
    headroom = avail - smallest
    if headroom > MEM_FLOOR:
        return                                   # healthy: stay quiet
    print("testmgr: !! THIS BOX CANNOT ADMIT ANY JOB — MemAvailable %d MB, "
          "smallest class needs %d MB, floor is %d MB"
          % (avail >> 20, smallest >> 20, MEM_FLOOR >> 20), flush=True)
    print("testmgr: !! admission needs avail-est_mem > floor, i.e. %d MB > %d MB, "
          "which is FALSE for every class%s."
          % (headroom >> 20, MEM_FLOOR >> 20,
             " (MemTotal %d MB — the floor is larger than the machine)"
             % (total >> 20) if total and MEM_FLOOR > total else ""), flush=True)
    print("testmgr: !! the run will proceed on the STARVATION path only — about "
          "one job per %ds, indefinitely. This is not a hang and not a hardware "
          "fault; it is the floor. See decide-t-mem-floor-policy-on-a-small-box."
          % int(STARVE_GRACE), flush=True)
# A lock whose heartbeat is older than this is dead, whatever its pid says: a
# SIGKILLed run leaves the file behind, and a stale lock that blocks every
# future run is exactly as bad as no lock at all.
HEARTBEAT_STALE = 120.0
HEARTBEAT_PERIOD = 10.0         # beat interval; must be << HEARTBEAT_STALE
# default work-weights for jobs with no learned duration yet, per class —
# used only for the progress estimate, never for scheduling
CLASS_WEIGHT = {"unit": 1.0, "qemu": 2.0, "selfhost": 60.0,
                "corpus": 45.0, "conformance": 90.0, "opt": 30.0, "esp-idf": 60.0,
                "guards": 20.0, "guards-py": 35.0}
# TWO TABLES KEYED BY CLASS, AND ADDING A CLASS TO ONE IS NOT AN ERROR ANYWHERE
# UNTIL A JOB OF THAT CLASS RUNS. Adding `guards` to CLASSES alone on
# 2026-09-01 got a KeyError out of write_live() a minute into the run -- after
# the compiler snapshot, after the probe, with the job already started. The
# assert costs nothing at import and names the cause instead of the symptom.
assert set(CLASS_WEIGHT) == set(CLASSES), (
    "CLASSES and CLASS_WEIGHT disagree: %s"
    % sorted(set(CLASS_WEIGHT) ^ set(CLASSES)))


def pid_alive(pid):
    try:
        os.kill(pid, 0)
        return True
    except OSError:
        return False


def find_runs():
    """Every testmgr on this box, whatever clone it belongs to. [(pid, repo, tier, age)]

    You cannot find these with pstree, and that is the point. reexec_scoped()
    re-execs testmgr inside a transient systemd scope (that is what applies the
    memory cap), so systemd ADOPTS it: PPID becomes 1, it leaves the launching
    shell's process tree, and it is not a job of that shell. Consequences:

      * a running testmgr is invisible to `pstree` / `jobs` -- it looks like
        nothing is happening;
      * killing the shell, or the agent session, does NOT kill it. It runs on,
        detached, until its global deadline.

    So orphans accumulate silently across sessions, and every orphan holds memory,
    which raises PSI, which makes NEW runs fail admission -- see admit_forced().
    The orphans are the cause; the starvation was only the symptom. A per-repo
    lock cannot see them (they are in other clones), so discovery has to be
    box-wide, by scanning /proc.
    """
    out = []
    me = os.getpid()
    for pid in os.listdir("/proc"):
        if not pid.isdigit() or int(pid) == me:
            continue
        try:
            with open("/proc/%s/cmdline" % pid, "rb") as f:
                argv = f.read().decode("utf-8", "replace").split("\0")
        except OSError:
            continue
        path = next((a for a in argv if a.endswith("testmgr.py")), None)
        if not path:
            continue
        # A process that merely CARRIES the command line is not a run: `timeout
        # 600 python3 tools/testmgr.py`, `bash -c "...testmgr.py..."`, gate.sh,
        # and systemd-run itself all match the argv scan. Counting them
        # inflated --status and, once co-tenancy started steering retries,
        # would have made a solo run believe it was contended — the run's own
        # `timeout` wrapper posing as its rival.
        try:
            exe = os.path.basename(os.path.realpath("/proc/%s/exe" % pid))
        except OSError:         # another user's process, or already gone
            continue
        if not exe.startswith("python"):
            continue
        tier = "?"
        for i, a in enumerate(argv):
            if a == "--tier" and i + 1 < len(argv):
                tier = argv[i + 1]
            elif a == "--quick":        # the shorthand is the same tier
                tier = "quick"
        # argv may hold a RELATIVE path (`tools/testmgr.py`), which resolves
        # against THAT process's cwd, not ours. Getting this wrong yields an
        # empty repo, which compares equal to no clone and unequal to ours.
        if not os.path.isabs(path):
            try:
                path = os.path.join(os.readlink("/proc/%s/cwd" % pid), path)
            except OSError:
                continue
        repo = os.path.dirname(os.path.dirname(os.path.realpath(path)))
        try:
            age = time.time() - os.path.getmtime("/proc/%s" % pid)
        except OSError:
            age = 0.0
        out.append((int(pid), repo, tier, age))
    return sorted(out)


def foreign_runs():
    """Runs belonging to a DIFFERENT clone on this box — our co-tenants.

    A run in our own repo is already excluded by the per-repo lock, so anything
    left is exactly what that lock cannot see: the watcher daemon's dedicated
    clone versus a dev checkout, or vice versa (see CONTENTION_SIGNALS).
    """
    return [r for r in find_runs() if r[1] != REPO]


def read_lock():
    try:
        with open(LOCK_PATH) as f:
            return json.load(f)
    except (OSError, ValueError):
        return None


def lock_state():
    """(state, info) where state is 'free' | 'live' | 'stale'.

    Liveness needs BOTH a live pid and a fresh heartbeat. A pid alone is not
    enough: pids get reused, and a wedged run that stopped heartbeating is not
    something a new run should defer to forever. A heartbeat alone is not enough
    either -- it could be a file nobody is updating.
    """
    info = read_lock()
    if not info:
        return "free", None
    age = time.time() - info.get("heartbeat", 0)
    if pid_alive(info.get("pid", -1)) and age < HEARTBEAT_STALE:
        return "live", info
    return "stale", info


def kill_run(pid, why):
    """Kill a wedged/superseded testmgr, WITHOUT killing the caller.

    Nor the caller's PARENT. `--pin` holds the repo lock for the whole pin and
    runs the gate as a child; that child reaching a kill path here means it is
    about to SIGKILL the pin that spawned it (exit 137, nothing pinned —
    bug-t-testmgr-pin-force-kills-its-own-parent). The lock-inheritance path in
    acquire_lock() is what makes the child never GET here; this is the backstop
    for whatever else learns to call kill_run. Weak after reexec_scoped() —
    systemd adopts the run, so getppid() becomes 1 — hence backstop, not fix.

    Group-killing is what we want -- a testmgr that dies leaving orphaned qemu
    or compiler children behind is half the reason the box gets starved in the
    first place. But `killpg(getpgid(pid))` is a loaded gun: if that process
    shares our process group (testmgr started plainly from a shell, no setsid),
    the group is the SHELL's, and group-killing it takes down the shell, this
    agent session, and every sibling job. The first run of this test SIGKILLed
    itself proving exactly that.

    So group-kill only a process that leads its own group (a scoped testmgr
    does -- see reexec_scoped/setsid), never our own group, and otherwise fall
    back to killing the single pid.
    """
    if not pid_alive(pid):
        return
    if pid in (os.getpid(), os.getppid()):
        print("testmgr: refusing to kill pid %d (%s) — it is us or our parent"
              % (pid, why), file=sys.stderr, flush=True)
        return
    try:
        pgid = os.getpgid(pid)
    except OSError:
        return
    try:
        if pgid == pid and pgid != os.getpgid(0):
            os.killpg(pgid, signal.SIGKILL)     # leader of its own group: safe
        else:
            os.kill(pid, signal.SIGKILL)        # shares our group: pid only
        print("testmgr: killed run pid %d — %s" % (pid, why), flush=True)
    except OSError:
        pass


# THE SCRATCH ROOT, read once. `$(TESTTMP)` is the directory the Makefile's
# recipes build into; its default is `/tmp`, so with the variable unset every
# derivation below is byte-identical to the literals that were here before.
#
# It is read at all because four expressions in make_dry_run(), plus TMP_RE,
# _REASON_TMP_RE and RUN_TMP, hardcoded the literal prefix as it appears in
# `make -n` output -- and the comment on them said what happens if the default
# ever moves: "all four go blind AT ONCE and fail silently -- no privatization
# (concurrent runs collide again) and no producer/consumer merge (which is how
# test-core#555/#556 went red on 2026-07-12). Teach them the value before
# setting it; do not set it and hope." This is teaching them the value.
#
# WHAT FOLLOWS IT AND WHAT DOES NOT is a per-site judgment, not a sweep:
#
#   follows  anything matching or generating a path that appears in RECIPE
#            text -- TMP_RE, the three make_dry_run expressions,
#            _REASON_TMP_RE, the pinned-path root, and RUN_TMP itself (the
#            privatized destination must sit under the same root the recipes
#            name, or the rewrite points the two halves at different files).
#
#   stays    paths OTHER tools own and write themselves: `/tmp/pxx-build-*`
#            (the self-host build's own per-invocation root), `/tmp/tbench-*`
#            and `/tmp/pasmith*` (the bench and the fuzzers),
#            `/tmp/pxx_c_conformance.*` (that script's own scratch). Those do
#            not read TESTTMP, so following it here would make the reaper stop
#            finding them -- a silent leak rather than a silent collision, but
#            silent either way.
TESTTMP = (os.environ.get("TESTTMP") or "/tmp").rstrip("/") or "/tmp"
TESTTMP_RE = re.escape(TESTTMP)
# ...and write it BACK, so every `make` this process starts expands $(TESTTMP)
# to the value the matchers above were built from. Reading it is not enough:
# make_dry_run() runs `make -n` with no env= and so inherits THIS environment,
# and if the variable is absent make applies its own default instead. Once that
# default stopped being /tmp (bug-a-testtmp-defaults-to-a-path-every-checkout-
# shares) the dry-run text named a root TMP_RE still matched -- so the
# privatizing rewrite prefixed RUN_TMP onto an ALREADY-per-checkout path and
# produced /tmp/testmgr-scratch-<pid>/pxx-testtmp-<...>/qc_nilpy26: compiled
# there, then `not found` at exec. Measured by tools/gate.sh quick, 2026-08-30.
#
# Set here rather than at each call site because there are four `make`
# invocations in this file and the next one must not have to know: an
# environment the whole process shares cannot go out of step with itself, where
# a per-call env= can. job_env()'s allowlist still drops it, so the job half is
# pinned separately in BASE_ENV_KEEP -- two mechanisms because there are two
# environments, not two policies.
os.environ["TESTTMP"] = TESTTMP


def reap_stale(info):
    """Clean up after a run that died without releasing its lock.

    NEVER REAPS OUR OWN SCRATCH, and that is not hypothetical bookkeeping: the
    pid here comes out of the LOCK FILE, and lock_state() says in its own
    docstring why that pid cannot be trusted for identity -- "pids get reused".
    A stale lock naming pid P plus a live run that has been handed P by the
    kernel means `%s/testmgr-scratch-P` IS this run's RUN_TMP, and the rmtree
    below would delete a live run's scratch out from under its own recipe. The
    symptom is a job that reports `ok: <path> [code=...]` for an artifact and
    then `ld: cannot find <same path>` a few steps later -- no error from the
    compiler, no error from the reaper, a red in whatever subject happened to
    own the file.

    THE OTHER TWO CLEANUP PATHS ALREADY GUARD THIS AND THIS ONE DID NOT.
    kill_run() refuses `pid in (os.getpid(), os.getppid())`, added after it
    SIGKILLed itself proving the point; sweep_orphan_tmp() skips
    `pid == os.getpid()` before it will rmtree. Three siblings, one predicate,
    two implementations of it -- the third is the one that stays wrong.

    Reachable-with-harm today only through call ORDERING (acquire_lock runs
    before the scratch is populated), which is a property of the callers and
    not of this function. Guarded here so the next caller does not have to know.
    tools/testmgr_reap_self_devtest.py is the positive control.
    """
    pid = info.get("pid", -1)
    kill_run(pid, "wedged (no heartbeat for >%ds)" % HEARTBEAT_STALE)
    scratch = "%s/testmgr-scratch-%d" % (TESTTMP, pid)
    if pid in (os.getpid(), os.getppid()):
        print("testmgr: refusing to reap scratch %s — it is ours or our "
              "parent's (stale lock naming a REUSED pid)" % scratch,
              file=sys.stderr, flush=True)
    elif os.path.isdir(scratch):
        shutil.rmtree(scratch, ignore_errors=True)
    try:
        os.unlink(LOCK_PATH)
    except OSError:
        pass


def file_sha256(path):
    """Strong hash of a file, or None if it is not there / not readable."""
    try:
        h = hashlib.sha256()
        with open(path, "rb") as f:
            for chunk in iter(lambda: f.read(1 << 20), b""):
                h.update(chunk)
        return h.hexdigest()
    except OSError:
        return None


def snapshot_compiler():
    """Copy the compiler into the run's scratch and return (path, sha256).

    Returns (None, None) if it cannot be taken, in which case jobs fall back to
    the repo path unchanged — a missing snapshot must never fail a run.
    """
    src = os.path.join(REPO, "compiler/pascal26")
    if not os.path.exists(src):
        return None, None
    try:
        os.makedirs(os.path.dirname(RUN_COMPILER), exist_ok=True)
        shutil.copy2(src, RUN_COMPILER)     # copy, deliberately: see RUN_COMPILER
        # ...and give it the LAYOUT it resolves units from. The compiler anchors
        # its search on ExeDir — its OWN directory, from ParamStr(0) — needing
        # ExeDir/builtin/ for the builtin units (builtinheap and friends) and
        # ExeDir/../lib/rtl for the RTL. Both are required; each alone still
        # fails, the builtin-only case with a *warning* and then "undefined
        # variable (IntToStr)" rather than anything naming a search path.
        #
        # A flat <scratch>/pascal26 has neither, and only ever worked through
        # parser.inc's CWD-relative fallback — every job's script starts
        # `cd REPO`, so the repo root carried it. That contract holds exactly as
        # long as a job KEEPS the repo root as its CWD. A job whose script cds
        # elsewhere — tools/run_pascal_conformance.sh compiles from inside the
        # suite dir, as conformance runners generally do — loses the fallback
        # and cannot resolve `uses sysutils` at all. Measured: 25 of 92 shard-0
        # programs FAIL with "unit source not found: builtinheap", which reads
        # exactly like a frontend regression and is entirely the harness.
        #
        # So mirror the repo's shape instead of depending on CWD: the binary in
        # <scratch>/compiler/ with builtin/ beside it and lib/ one level up,
        # both symlinked to the real trees. The symlinks pin no sources — the
        # snapshot never did, and jobs already compile against the live tree;
        # it pins the compiler BYTES against a concurrent rebuild, unchanged.
        # (Teardown is shutil.rmtree in every path — drop_run_tmp, the orphan
        # sweep, reap_stale — which unlinks a symlink instead of recursing
        # through it, so the real lib/ is not reachable from cleanup.)
        for rel in ("lib", "compiler/builtin"):
            ln = os.path.join(RUN_TMP, rel)
            if not os.path.lexists(ln):
                os.symlink(os.path.join(REPO, rel), ln)
    except OSError as e:
        print("testmgr: could not snapshot the compiler (%s) — running against "
              "the repo path; a concurrent rebuild can still corrupt this run" % e,
              flush=True)
        return None, None
    return RUN_COMPILER, file_sha256(RUN_COMPILER)


def drop_run_tmp():
    """Remove THIS run's scratch dir. Registered atexit — see sweep_orphan_tmp.

    Safe to delete on exit: RUN_TMP holds built test binaries, not the per-job
    logs a report points at (those live in `logdir`, kept deliberately).
    """
    shutil.rmtree(RUN_TMP, ignore_errors=True)


def sweep_orphan_tmp():
    """Reclaim scratch dirs belonging to runs that no longer exist.

    Cleanup previously existed ONLY on the abnormal path: reap_stale() removes
    a scratch dir, but only when a *live* run notices a wedged predecessor
    through the lock file. A normal exit released the lock and left its
    ~375 MB scratch dir behind forever.

    That is not a slow leak on a watcher box. `/tmp` on xeon is a **31 GB
    tmpfs — RAM** — and the daemon starts a run every cycle: 7.3 GB
    accumulated in under three hours (2026-07-31), on track to exhaust the
    whole tmpfs overnight and to compete for the very memory testmgr's
    scheduler packs jobs against. A full /tmp then fails jobs that are
    perfectly healthy, i.e. it manufactures reds.

    Liveness is the pid in the directory name: if the process is gone the dir
    is garbage, whoever created it and however it died (including SIGKILL and
    power cuts, which no atexit can cover).
    """
    # (a) pid-suffixed dirs: liveness is the pid, so this also reclaims what a
    # SIGKILL left behind — and SIGKILL is routine here, because testmgr kills
    # its own over-budget jobs, which is exactly why the EXIT trap inside
    # run_c_conformance.sh cannot be relied on (a trap never runs on SIGKILL).
    for pat, sep in ((TESTTMP + "/testmgr-scratch-*", "-"),
                     ("/tmp/pxx_c_conformance.*", "."),
                     # the self-host build's per-invocation root (Makefile
                     # PXX_TMP); pid-keyed for exactly this reason
                     ("/tmp/pxx-build-*", "-")):
        for p in glob.glob(pat):
            try:
                pid = int(p.rsplit(sep, 1)[1])
            except (ValueError, IndexError):
                continue                  # not ours / not pid-suffixed
            if pid == os.getpid():
                continue
            try:
                os.kill(pid, 0)           # alive: leave it strictly alone
            except ProcessLookupError:
                shutil.rmtree(p, ignore_errors=True)
            except PermissionError:
                pass                      # another user's live run

    # (b) age-reaped dirs from the ENDLESS idle paths (bench/fuzz rounds). These
    # carry no pid, and on a box left running overnight they are monotonic:
    # ~130 MB/hour measured on xeon. Own cleanup landed alongside this, so the
    # sweep is the backstop for rounds killed mid-flight.
    now = time.time()
    for pat, keep in (("/tmp/tbench-*", IDLE_KEEP_SECS),
                      ("/tmp/pasmith.*", IDLE_KEEP_SECS),
                      ("/tmp/pasmith-check.*", IDLE_KEEP_SECS)):
        for p in glob.glob(pat):
            try:
                if os.path.isdir(p) and now - os.path.getmtime(p) > keep:
                    shutil.rmtree(p, ignore_errors=True)
            except OSError:
                pass

    # (c) Per-job log dirs are KEPT (reports cite their paths) but bounded both
    # ways: by age, and by count, so a busy night cannot accumulate unboundedly
    # inside the age window (128 dirs / 392 MB observed in well under 24h).
    logdirs = []
    for p in glob.glob(TESTTMP + "/testmgr-*"):
        if p.startswith(TESTTMP + "/testmgr-scratch-"):
            continue
        try:
            if os.path.isdir(p):
                logdirs.append((os.path.getmtime(p), p))
        except OSError:
            pass
    logdirs.sort(reverse=True)                       # newest first
    cutoff = now - LOGDIR_KEEP_SECS
    spent = 0
    for i, (mtime, p) in enumerate(logdirs):
        # Age and count first: they are free, and on a quick-tier box they are
        # the only bounds that ever bite.
        if i >= LOGDIR_KEEP_MAX or mtime < cutoff:
            shutil.rmtree(p, ignore_errors=True)
            continue
        # Newest-first means the budget is spent on the dirs most likely to be
        # cited by a report still being read. A dir that alone exceeds the whole
        # budget still survives as the newest, which is deliberate: the point is
        # to stop forty of them accumulating, not to make the current run's logs
        # unavailable.
        spent += _count_inodes(p, LOGDIR_KEEP_INODES - spent + 1)
        if spent > LOGDIR_KEEP_INODES and i > 0:
            shutil.rmtree(p, ignore_errors=True)


def _count_inodes(path, cap):
    """Files+dirs under `path`, giving up once `cap` is passed.

    Bounded because the caller only needs to know WHETHER a budget is exceeded,
    and an unbounded walk of a full tier's log dir is ~9,000 stats per dir per
    sweep -- paid on every run, to re-derive a number that stopped mattering the
    moment it crossed the line.
    """
    n = 0
    try:
        for _root, dirs, files in os.walk(path):
            n += len(dirs) + len(files)
            if n > cap:
                return n
    except OSError:
        pass
    return n


def start_heartbeat(tier):
    """Beat from a daemon thread, for the WHOLE process lifetime.

    Not from the scheduler loop: build_compiler() and calibrate() run for
    minutes before the loop is even reached, and a heartbeat that only ticks
    while scheduling would go stale during a perfectly healthy build -- so a
    second run would declare us wedged and kill us mid-build. Liveness must mean
    "this process exists and is not frozen", which is a property of the process,
    not of one phase of it.
    """
    def beat():
        while True:
            info = read_lock()
            if not info or info.get("pid") != os.getpid():
                return          # someone force-took the lock: stop pretending
            info["heartbeat"] = time.time()
            info["tier"] = tier
            write_json_atomic(LOCK_PATH, info)
            time.sleep(HEARTBEAT_PERIOD)
    t = threading.Thread(target=beat, daemon=True)
    t.start()
    return t


def release_lock():
    """Drop the lock if it is still ours.

    Covers clean exit, exception and SIGINT/SIGTERM (atexit). It cannot cover
    SIGKILL or a power cut -- which is exactly why liveness is a HEARTBEAT and
    not merely the presence of this file: the stale path reclaims what this
    function never got to release.
    """
    info = read_lock()
    if info and info.get("pid") == os.getpid():
        try:
            os.unlink(LOCK_PATH)
        except OSError:
            pass


LOCK_INHERIT_ENV = "TESTMGR_LOCK_INHERITED"


def inherited_lock_owner():
    """The pid that holds the repo lock ON OUR BEHALF, if any.

    Set by run_pin() on the gate child it spawns. Survives reexec_scoped(),
    because that re-exec inherits os.environ -- the same property TESTMGR_SCOPED
    already relies on to avoid re-scoping forever.
    """
    try:
        pid = int(os.environ.get(LOCK_INHERIT_ENV, ""))
    except ValueError:
        return None
    return pid if pid > 0 else None


def acquire_lock(force):
    """Refuse to pile onto a live run; reclaim a dead one. Returns True if ours.

    Piling on is not harmless: admission is gated on GLOBAL machine memory, so a
    second run does not merely queue behind the first -- it competes with it,
    and both starve. "Re-running doesn't kill the old one" and "testmgr hangs"
    are the same bug seen from two ends.

    INHERITED LOCKS. `--pin` holds the lock for the whole pin -- gate included,
    deliberately, so nothing rebuilds compiler/pascal26 under stabilize-fast's
    feet -- and then runs the gate as a child of itself. That child must neither
    take the lock nor kill its holder: the holder is its own parent, and killing
    it is exit 137 with nothing pinned. `--force` meant "the lock you will find
    is mine, proceed"; it was implemented as "kill whoever holds it".

    So ownership is passed DOWN explicitly instead. The child does not acquire,
    does not release (release_lock already no-ops on a pid that is not ours) and
    does not heartbeat (start_heartbeat's beat loop returns for the same reason)
    -- the parent does all three for the whole window.
    """
    owner = inherited_lock_owner()
    if owner is not None:
        info = read_lock()
        if info and info.get("pid") == owner and pid_alive(owner):
            print("testmgr: using the repo lock held by pid %d (inherited)"
                  % owner, flush=True)
            return True
        # The lock we were promised is gone -- force-taken by a third run, or
        # its holder died. Refusing is right either way: the window this run was
        # supposed to be protected by no longer exists, and the alternative is
        # to start killing processes on behalf of a parent that may itself be
        # dead. The pin above us reports the gate rc and pins nothing.
        print("testmgr: the inherited lock (pid %d) is gone — refusing to "
              "take one of my own" % owner, file=sys.stderr)
        return False

    state, info = lock_state()
    if state == "live" and not force:
        ago = int(time.time() - info.get("started", time.time()))
        print("testmgr: a run is ALREADY LIVE (pid %d, tier %s, started %dm%02ds ago)"
              % (info.get("pid", -1), info.get("tier", "?"), ago // 60, ago % 60),
              file=sys.stderr)
        print("         Two runs compete for the same memory gates and starve each "
              "other.\n"
              "         Wait for it, or re-run with --force to kill it and take over.",
              file=sys.stderr)
        return False
    if state == "live" and force:
        print("testmgr: --force — killing the live run (pid %d) and taking over"
              % info.get("pid", -1), flush=True)
        kill_run(info.get("pid", -1), "superseded by --force")
        reap_stale(info)
    elif state == "stale":
        reap_stale(info)
    # Claim it NOW, not at the first scheduler tick. build_compiler() runs for
    # minutes before the loop starts, and a lock that does not exist yet is a
    # lock that does not work: a second run would sail straight through the
    # check and race us. That race is not merely wasteful -- both runs build
    # into the SAME fixed paths (/tmp/pascal26-build, -verify), so the self-host
    # fixedpoint job compares one run's binary against the other's and reports a
    # byte-1 difference. A FAKE self-host regression, on the very gate that
    # blesses the stable binary. Observed while testing this lock.
    write_json_atomic(LOCK_PATH, {
        "pid": os.getpid(), "tier": "?",
        "started": time.time(), "heartbeat": time.time()})
    return True


def write_json_atomic(path, obj):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    tmp = path + ".tmp"
    with open(tmp, "w") as f:
        json.dump(obj, f)
    os.replace(tmp, path)


def sample_sessions(sids):
    """One /proc sweep: {session id: (rss_bytes, cpu_seconds)} for the given
    session leaders.  cpu includes reaped children (cutime/cstime) plus live
    members, so a job's cores-used = cpu_seconds / wall."""
    agg = {s: [0, 0.0] for s in sids}
    hz = os.sysconf("SC_CLK_TCK")
    page = os.sysconf("SC_PAGE_SIZE")
    for pid in os.listdir("/proc"):
        if not pid.isdigit():
            continue
        try:
            with open("/proc/%s/stat" % pid) as f:
                st = f.read()
        except OSError:
            continue
        rest = st[st.rindex(")") + 2:].split()   # fields after comm
        sid = int(rest[3])
        if sid not in agg:
            continue
        agg[sid][0] += int(rest[21]) * page                    # rss
        agg[sid][1] += (int(rest[11]) + int(rest[12]) +        # utime+stime
                        int(rest[13]) + int(rest[14])) / hz    # +children
    return agg

# A recipe line that INVOKES a compiler — the boundary split_jobs cuts on.
#
# Two spellings, not one. Track A/C/N/P targets run the HEAD compiler
# (`./compiler/pascal26`); Track B's `lib-test` and `demos` run the PINNED
# stable (`$(PXX_STABLE)` -> stable_linux_amd64/default/pinned) because B must
# never rebuild the compiler. Matching only the first meant lib-test's 824
# expanded lines contained zero recognised compile boundaries and collapsed into
# ONE job — so a red would have said "lib-test#00 failed" without naming which
# of its 48 steps, which is not a usable regression signal.
#
# Verified inert for every existing tier before widening: no target currently in
# TIERS invokes the stable compiler at line start, so no job identity moves.
# (That check matters — renumbering jobs reads as mass migration in tstate, see
# bug-t-optdiff-positional-sharding-migrates-job-identity.)
COMPILE_RE = re.compile(
    r"^\.?/?(?:" + re.escape(COMPILER)
    + r"|stable_[A-Za-z0-9_]+/[A-Za-z0-9_.-]+/(?:pinned|latest))\b")
# A shell script HANDED the compiler (`sh test/x.sh ./compiler/pascal26 /tmp`) is
# a self-contained test that compiles inside the script, so COMPILE_RE cannot
# see it. split_jobs treats one as a job of its own, and never as part of a
# target's setup prologue. Four of them opened test-nilpy and so WERE its
# prologue -- test-nilpy#00, on which all 1119 other jobs depended -- and at
# full-tier load that job ran past its 90 s budget and took the whole target
# down as "not run" (seven, at 688fa4b898). test-core#00 had two the same way.
SCRIPT_TEST_RE = re.compile(
    r"^(?:sh|bash)\s+\S+\.sh\s+\.?/?" + re.escape(COMPILER) + r"\b")
# corpus trees under library_candidates/ are gitignored scratch; a box that
# hasn't fetched them must SKIP the jobs that reference them, not fail them
#
# The character class is a WHITELIST, not "anything but a separator". The old
# `[^/\s"']+` also accepted punctuation, so it matched the PROSE inside a shell
# SKIP message — `echo "stb_sprintf_probe: SKIP (no library_candidates/stb)"` —
# and extracted the corpus `stb)`. No such directory can ever exist, so the job
# self-skipped permanently on every host, fetched or not, and the remedy the
# warning printed (`install_lib_candidates.sh stb)`) was itself invalid.
# bug-t-corpus-regex-invents-phantom-tree.
#
# ...AND THE SAME DEFECT CAME BACK ONE CHARACTER NARROWER. Tightening the class
# removed `)` and kept `.`, so a SENTENCE-ENDING FULL STOP is still swallowed:
# the test-zlib recipe carries the shell-comment line
#
#     : '  other zlib header still resolves out of $(ZLIB_SRC).'; \
#
# which `make -n` hands over as `... out of library_candidates/zlib.`, and the
# capture is `zlib.`. `library_candidates/zlib.` is not a directory, so the job
# self-skipped as `corpus absent: library_candidates/zlib.` on a box where the
# corpus had been sitting since 2026-08-29. Measured on seven: full tier at
# 18:02Z RAN test-zlib (skips 6, holes 1); the tier at 18:37Z skipped it (skips
# 7, holes 2), and the comment line landed at 18:20Z in 2523453c4 -- the commit
# whose whole purpose was to make this row measurable. Seventeen minutes.
#
# So the capture may not END with a dot. A dot inside a name is left alone (no
# corpus has one today, and the class has always allowed it); a trailing one
# cannot be part of any directory name and is always prose. Fixing the regex
# rather than the comment because the comment is one writer away from coming
# back, and the next prose sentence to end in a corpus path would land
# somewhere with no repro at all.
CORPUS_RE = re.compile(
    r"library_candidates/([A-Za-z0-9_+-](?:[A-Za-z0-9_.+-]*[A-Za-z0-9_+-])?)")
# Corpus trees are gitignored scratch under more than one root. `lib-test`
# reaches external/synapse, which no Makefile guard protects — so before this
# table existed, enrolling lib-test made the full tier permanently RED on any
# box that had not fetched it, which is the opposite of a useful signal.
# Each entry is (regex over a recipe line, directory root, how to fetch it).
# ---- host CPU capability requirements ---------------------------------------
# A job that needs an instruction this silicon does not implement can never pass
# here, and a RED for that reason is strictly worse than a SKIP: it masks a
# future real regression in the same job permanently, and every later run reads
# it as STILL-RED rather than as coverage loss. Same argument as the corpus
# guard below, moved from the filesystem to the CPU.
#
# Entries are (job-line regex, /proc/cpuinfo flag, human name). EMPTY on
# purpose. Its one entry skipped `test_hw_random_intrinsics` where cpuinfo has
# no rdrand (seven, a Westmere Xeon E5645) because it SIGILLed there. That
# SIGILL was a real bug, not missing silicon: __pxxHwRandom64 executed RDRAND
# after the probe said no, which any user on such a CPU hits, and the skip hid
# it until a plain `make test` failed the release rehearsal. The draw now asks
# the probe and the row passes on seven, so the entry is gone. Before adding
# one, check that the program cannot answer "absent" itself: a capability
# probe that dies without the capability is the defect.
HOST_CAPS = [
]


# ---- host TOOL requirements -------------------------------------------------
# The CPU guard above, moved from the silicon to $PATH. A cross job runs its
# binary through tools/run_target.sh, which `need`s the matching qemu-user
# emulator and exits 2 when it is absent -- so on a box that never installed
# one, every job of that target goes RED and reads as a defect in the tree.
#
# Not hypothetical, and the bill has already been paid: in
# rejected/regression-cascade-154d1aa3fba6, TEN of eighteen "newly red" jobs on
# a fresh watcher box were a missing i386 loader and an absent cross sysroot,
# auto-filed at prio 70 against twelve innocent commits and costing three agents
# a triage cycle. The corpus guard below already solved this exact shape for the
# filesystem -- skip, and name the one command that fixes it -- and its argument
# transfers whole: a red is strictly worse than a skip because it masks a future
# real regression in that job permanently, while every later run reads it as
# STILL-RED rather than as coverage loss.
#
# PRESENCE ONLY, deliberately. Whether the emulator WORKS is what the job
# answers; whether it EXISTS is what the harness can answer without running it.
# And only the arches run_target.sh `need`s unconditionally: `x86_64` execs
# natively and `i386` tries the native path FIRST and falls back to qemu, so an
# absent qemu-i386 is not proof that job cannot run. Skipping it would remove
# coverage on a box that has ia32 emulation in the kernel -- the same
# asymmetry host_cpu_flags() argues for, and in the same direction: when in
# doubt, RUN the job.
HOST_TOOLS = [
    ("aarch64", "qemu-aarch64"),
    ("arm32",   "qemu-arm"),
    ("riscv32", "qemu-riscv32"),
    ("riscv64", "qemu-riscv64"),
    ("xtensa",  "qemu-xtensa"),
]
RUN_TARGET_RE = re.compile(r"run_target\.sh\s+([A-Za-z0-9_]+)")


def missing_emulators():
    """{arch: binary} for the emulators this box does not have on PATH."""
    return {arch: exe for arch, exe in HOST_TOOLS
            if shutil.which(exe) is None}


def host_cpu_flags():
    """The host CPU's feature flags, lowercased. Empty set when unknown.

    Unknown must mean "do not skip", NOT "skip": absence of evidence about the
    CPU is not evidence the CPU lacks the instruction. A wrong SKIP removes
    coverage silently on a capable box, which is the failure this whole guard
    exists to prevent -- a wrong RED merely costs one triage. So the two error
    directions are deliberately NOT symmetric, and this one fails toward running
    the job. (x86 spells it `flags`; aarch64 spells it `Features`.)
    """
    try:
        with open("/proc/cpuinfo") as fh:
            for line in fh:
                k, _, v = line.partition(":")
                if k.strip().lower() in ("flags", "features"):
                    return set(v.lower().split())
    except OSError:
        pass
    return set()


def apply_host_tool_skips(jobs, absent):
    """Skip every job that would run a binary through an absent emulator.

    -> the number skipped. A job ALREADY skipped keeps its existing reason: the
    first one is the actionable one, and re-labelling it with a second true
    sentence buries the command that would fix it.
    """
    if not absent:
        return 0
    n = 0
    for j in jobs:
        if j.status == "skip":
            continue
        arches = set()
        for ln in j.lines:
            arches.update(RUN_TARGET_RE.findall(ln))
        hit = sorted(arches & set(absent))
        if not hit:
            continue
        names = ", ".join(absent[a] for a in hit)
        j.status = "skip"
        j.skip_reason = (SKIP_HOST_TOOL_ABSENT + " %s — this box has no %s on "
                         "PATH, so the job cannot run here and a red would say "
                         "nothing about the tree; install it with "
                         "tools/install_qemu.sh" % (names, names))
        n += 1
    if n:
        print("testmgr: %d job(s) SKIPPED — no %s on PATH. That is coverage this "
              "box is not providing, not a verdict on the tree; run "
              "tools/install_qemu.sh to close it."
              % (n, ", ".join(sorted(absent.values()))), flush=True)
    return n


# ---- ESP SYSTEM emulators and ESP-IDF --------------------------------------
# The ESP suites need a different emulator from HOST_TOOLS above: Espressif's
# qemu-system FORK, which is the only qemu with an esp32/esp32s3/esp32c3
# machine. Stock qemu-system-xtensa/-riscv32 (10.2.1 measured on plexus) have
# none, and the qemu-USER binaries twatch fingerprints are a third thing again,
# so neither PATH nor the archive can answer "can this box run an ESP row".
#
# THE RECIPES SKIP INLINE AND EXIT 0. Each row is
# `QEMU=$(ls ~/.espressif/...); if [ -z "$QEMU" ]; then echo "... not
# installed; ... skipped"; else ...` -- so on a box without the fork every row
# prints a sentence and the target passes. Enrolled as-is, that is a GREEN for
# ~30 assertions that never ran, which is worse than not being enrolled: an
# unenrolled suite is an absence, this would be a false statement. So the
# harness checks first and SKIPS with a hole-counted reason; the recipe's own
# guard then never decides anything under testmgr.
#
# EITHER fork absent skips the WHOLE target. The recipes run both chips, and
# with one fork missing they would run half their rows and inline-skip the
# other half silently -- a green that means one chip. That is the one place
# this deliberately departs from HOST_TOOLS' "when in doubt, RUN": there the
# job fails loudly when the tool is missing, here it passes quietly, so the
# asymmetry points the other way. install_esp32_target.sh installs both.
#
# The globs are the recipes' own, verbatim (and tools/esp_run_bare.sh's);
# testmgr_esp_skip_devtest.py fails if esp_run_bare.sh stops containing them.
# bug-t-the-esp-bare-suite-is-in-no-tier-so-nothing-ever-runs-it
ESPRESSIF_QEMU = (
    ("qemu-system-riscv32",
     "$HOME/.espressif/tools/qemu-riscv32/*/qemu/bin/qemu-system-riscv32"),
    ("qemu-system-xtensa",
     "$HOME/.espressif/tools/qemu-xtensa/*/qemu/bin/qemu-system-xtensa"),
)
ESP_IDF_EXPORT = "$HOME/esp/esp-idf/export.sh"
# target -> what it needs. test-esp-idf builds real IDF projects AND runs them
# through tools/esp_run.sh, which resolves the same qemu fork.
ESP_SUITES = {
    "test-esp-bare":      ("qemu",),
    "test-esp-softfloat": ("qemu",),
    "test-esp-idf":       ("qemu", "idf"),
}
ESP_INSTALL_HINT = "tools/install_esp32_target.sh"


def _expand_home(pattern, home):
    return pattern.replace("$HOME", home)


def missing_esp_prereqs(home=None):
    """{"qemu": [names], "idf": [names]} for what this box lacks; empty lists
    when present. `home` is injectable for the devtest."""
    home = home or os.path.expanduser("~")
    qemu = [name for name, pat in ESPRESSIF_QEMU
            if not any(os.access(p, os.X_OK)
                       for p in glob.glob(_expand_home(pat, home)))]
    idf = [] if os.path.isfile(_expand_home(ESP_IDF_EXPORT, home)) \
        else ["ESP-IDF (%s)" % ESP_IDF_EXPORT]
    return {"qemu": qemu, "idf": idf}


def apply_esp_skips(jobs, missing):
    """Skip every job of an ESP suite whose prerequisites this box lacks.
    -> the number skipped. An already-skipped job keeps its first reason."""
    n = 0
    for j in jobs:
        if j.status == "skip":
            continue
        needs = ESP_SUITES.get(j.target)
        if not needs:
            continue
        lacking = [x for kind in needs for x in missing.get(kind, [])]
        if not lacking:
            continue
        j.status = "skip"
        j.skip_reason = (SKIP_HOST_TOOL_ABSENT + " %s — the ESP suites run under "
                         "Espressif's qemu-system fork (stock qemu has no ESP "
                         "machine), and without it every row would print "
                         "'not installed' and pass; install with %s"
                         % (", ".join(lacking), ESP_INSTALL_HINT))
        n += 1
    if n:
        print("testmgr: %d ESP job(s) SKIPPED — this box lacks %s. That is ESP "
              "coverage this box is not providing, not a verdict on the tree; "
              "run %s to close it."
              % (n, ", ".join(sorted({x for v in missing.values() for x in v})),
                 ESP_INSTALL_HINT), flush=True)
    return n


# ---- host DEVELOPMENT LIBRARY requirements ---------------------------------
# The THIRD face of one guard: the silicon (HOST_CAPS), then $PATH (host tools
# above), and now the filesystem's development headers. Same argument each
# time -- a prerequisite that cannot be satisfied should announce itself, not
# be reported as a defect in the code.
#
# MEASURED 2026-09-05, and the bill is eighteen tickets. seven's dist-upgrade
# REMOVED libgtk2.0-dev and libgtk-3-dev (installed 08-29, gone during
# 15:20-17:30, reinstalled by hand 17:59:31). Five test-core jobs went RED at
# 17:58:11 and auto-filed at 17:58:16 -- 75 seconds before the reinstall. That
# was the FOURTH batch wearing those same five names; the other three had three
# different real causes, and folding them together would have erased two
# genuine fixes. A red asserts "the tree is broken"; a skip says "this was not
# measured here". Only the second is true when a package is missing.
#
# THE PATHS ARE DERIVED FROM THE COMPILER, NEVER RESTATED. If this guard
# carried its own copy of the search roots it would drift the moment the
# compiler moved one, and a guard probing a path nothing uses passes every job
# forever -- the exact failure this whole family exists to prevent. Only the
# PACKAGE NAMES are restated, because the compiler does not know them and they
# are the actionable half.
DEV_PKG_BY_ROOT = [
    ("/usr/include/gtk-3.0", "libgtk-3-dev"),
    ("/usr/include/gtk-2.0", "libgtk2.0-dev"),
    ("/usr/include/glib-2.0", "libglib2.0-dev"),
    ("/usr/include/pango-1.0", "libpango1.0-dev"),
    ("/usr/include/cairo", "libcairo2-dev"),
]
# Where `uses <name>` lands when nothing in the tree matches. frankD traced it
# with strace rather than reading it: the resolver misses the source dir,
# lib/rtl, lib/pcl, lib/asmcore, compiler/builtin and lib/crtl/include in
# order, then opens this absolute path. A test/my_gtk.h in the same directory
# is NOT consulted -- the resolver looks for <name>.pas/.pp/.c/.h and never a
# my_* spelling, and the test still compiles from a directory that has none.
_USES_FALLBACK_RE = re.compile(
    r"ConcatThree\(\s*'([^']*)'\s*,\s*cName\s*,\s*'\.h'")
# ...and the arm whose root is an EXPRESSION rather than a literal, which the
# regex above cannot see by construction:
#
#     ConcatThree(CGtkIncludeRoot + 'gtk/', cName, '.h', path);
#
# CGtkIncludeRoot is a function returning one of three version roots. When the
# gtk root was a literal this file found it; the moment it moved behind that
# function the extraction above silently lost it, and five gtk jobs on a box
# with gtk-3.0 INSTALLED were skipped as "host dev dependency absent" --
# measured 2026-09-06, and `./compiler/pascal26 test/test_c_gtk_types.pas`
# compiles on the same box. A false skip, which is worse than a false red
# because a red is loud and a skip is silent.
#
# NOT A HARDCODED '/usr/include/gtk-3.0'. That is the mistake this guard's own
# devtest records making one file over: a fallback flip from gtk-2.0 to gtk-3.0
# turned a correct assertion red three minutes after it was written. The
# version arms are read out of the function body, so a flip is followed rather
# than re-broken, and ALL of them are taken because testmgr cannot know which
# CGtkVersion a given job will select -- over-resolving means "run it and let
# it fail honestly", which is the direction this file must err in.
_GTK_ROOT_FN_RE = re.compile(
    r"function\s+CGtkIncludeRoot\b.*?\bbegin\b(.*?)\bend;", re.S)
_GTK_ROOT_LIT_RE = re.compile(r"Result\s*:=\s*'([^']*)'")
UNIT_SEARCH_DIRS = ("lib/rtl", "lib/pcl", "lib/asmcore", "compiler/builtin",
                    "lib/crtl/include")
_DASH_I_RE = re.compile(r"-I(/usr/include/[^\s'\"]+)")
# The unit search path is ON THE COMMAND LINE, not in a list I can keep here.
# `-Futest/chdrstatic` / `-Itest/chdrstatic` is how test-local units resolve,
# and a static UNIT_SEARCH_DIRS missed 47 of them -- every one a FALSE SKIP.
_DASH_FU_RE = re.compile(r"-(?:Fu|I)([^\s'\"]+)")
_XVFB_RE = re.compile(r"\bxvfb-run\b")
# `[ \t]*` AND NOT `\s*`, AND THE DIFFERENCE IS 1082x. Under re.M, `^` matches
# at every line start and `\s` matches NEWLINES, so `^\s*` can begin at one line
# start, run through blank lines, and fail to find `uses` -- then do it again
# from the next line start, and the next. That is quadratic in the number of
# leading-whitespace line starts, and it does not degrade gracefully: it sits at
# nothing until one file crosses a threshold.
#
# Measured 2026-09-17 over the 1902 sources the dev-library guard actually
# opens: `compiler/builtin/pylib.pas` ALONE took 194.2s of a 194.8s total, and
# the other 1901 files together took 0.6s. With this pattern the whole set is
# 0.2s. **A POINT MASS, NOT A SLOPE** -- which is why every sampling design
# misses it: an every-15th-job timing sample over the same population showed no
# difference at all and projected three seconds for a scan that takes three
# minutes.
#
# The match SET is unchanged and that is measured, not argued: `\s*` can only
# span whitespace, so both spellings find the same `uses` clauses, and the names
# extracted were byte-identical on all 1902 files.
#
# It is NOT a memoisation problem. The scan opens 1902 distinct files across
# 2562 jobs, so caching the parse removes about a quarter of the calls and none
# of the cost; a memo was written first, measured at roughly 1x, and dropped.
_USES_RE = re.compile(r"^[ \t]*uses\s+([^;]+);", re.I | re.M)


def _strip_pascal_comments(text):
    """Comments and string literals blanked, newlines kept. -> str

    Because `uses` is an ENGLISH WORD and this file's own tests are full of
    prose. Two jobs survived every other rule by matching "Uses only the
    language surface that ALL backends support today" in a header comment,
    which yielded `i386` as a unit name and would have SKIPPED the
    cross-portable conformance harness on a healthy box. Newlines are
    preserved so the ^-anchored scan still sees real line starts.
    """
    out, i, n = [], 0, len(text)
    while i < n:
        c = text[i]
        if c == "{":
            j = text.find("}", i)
            j = n if j < 0 else j + 1
        elif c == "(" and text[i:i + 2] == "(*":
            j = text.find("*)", i + 2)
            j = n if j < 0 else j + 2
        elif c == "/" and text[i:i + 2] == "//":
            j = text.find("\n", i)
            j = n if j < 0 else j
        elif c == "'":
            j = text.find("'", i + 1)
            j = n if j < 0 else j + 1
        else:
            out.append(c)
            i += 1
            continue
        out.append("".join(ch if ch == "\n" else " " for ch in text[i:j]))
        i = j
    return "".join(out)


def uses_fallback_roots():
    """EVERY absolute path `uses <name>` falls back to, in order. -> [str]

    ALL of them, not the first. The resolver tries `/usr/include/<name>.h` and
    then `/usr/include/gtk-2.0/gtk/<name>.h`, and frankD's strace shows the
    first missing and the second opening. A guard that checked only the first
    would declare the dependency absent while the unit resolves perfectly --
    a FALSE SKIP, which is worse than the false red it replaces because a red
    is loud and a skip is silent.

    An empty list is a FAILURE the caller must report, not a reason to pass:
    it means the compiler moved its fallbacks and this guard has stopped being
    about anything. Read from pasparser_proc.inc so the two cannot disagree.
    """
    try:
        with open(os.path.join(REPO, "compiler", "pasparser_proc.inc"),
                  encoding="utf-8", errors="replace") as f:
            src = f.read()
    except OSError:
        return []
    roots = _USES_FALLBACK_RE.findall(src)
    m = _GTK_ROOT_FN_RE.search(src)
    if m:
        for r in _GTK_ROOT_LIT_RE.findall(m.group(1)):
            if r not in roots:
                roots.append(r + "gtk/")
    return roots


def _pkg_for(path):
    for root, pkg in DEV_PKG_BY_ROOT:
        if path.startswith(root):
            return pkg
    return None


_UNIT_DIR_CACHE = {}


def _dir_lower(d):
    """Lowercased filenames in one repo directory, cached. -> set

    CASE-INSENSITIVELY, because Pascal is: `uses SysUtils` resolves
    lib/rtl/sysutils.pas. A case-SENSITIVE check here reported 83 healthy jobs
    as missing a host package on a box that has every package -- including
    compiler/compiler.pas, the self-host job -- and every one of them would
    have become a SILENT SKIP. Caught by a dry run over 2206 jobs before this
    shipped; it is the exact "guard aimed at the wrong population" this whole
    family is about, pointed at itself.
    """
    if d not in _UNIT_DIR_CACHE:
        try:
            _UNIT_DIR_CACHE[d] = {f.lower()
                                  for f in os.listdir(os.path.join(REPO, d))}
        except OSError:
            _UNIT_DIR_CACHE[d] = set()
    return _UNIT_DIR_CACHE[d]


def _job_unit_dirs(job):
    """Every unit search dir this job's own command line names.

    -> tuple, or None meaning "not statically knowable, do not judge this job".

    Derived from the recipe rather than restated here, for the same reason
    the fallback roots are read out of the compiler: a list of directories
    maintained beside the thing it describes goes stale silently, and stale
    here means the guard reports a unit ABSENT that the compiler resolves --
    a skip, and a skip is invisible.
    """
    out = []
    for ln in job.lines:
        for d in _DASH_FU_RE.findall(ln):
            if "$" in d or "`" in d:
                # A search path the SHELL computes -- test-core's fgl rung
                # builds -Fu$fglsrc from whichever corpus tree exists. I
                # cannot evaluate it, and "I cannot evaluate it" must mean DO
                # NOT SKIP: an unknown path is not an absent one, and this
                # guard's mistakes are silent while the red it replaces is
                # loud. That job also does its own absence check already.
                return None
            if d.startswith("/usr/") or d in out:
                continue
            out.append(d)
    return tuple(out)


def _in_tree_unit(name, srcdir, extra=()):
    lo = name.lower()
    for d in (srcdir,) + tuple(extra) + UNIT_SEARCH_DIRS:
        names = _dir_lower(d)
        for ext in (".pas", ".pp", ".c", ".h", ".inc"):
            if lo + ext in names:
                return True
    return False


def missing_dev_requirement(job, fallback_roots):
    """What this job needs from the host and cannot get. -> (what, pkg) or None.

    Three rules, each derived from text in the tree rather than from a list of
    test names -- an exclusion list is the part that rots, and the population
    here is already four packages across three profiles, so a single flag was
    never going to fit it.

    THIS ARM OWNS *ABSENT*, AND ONLY ABSENT. It never runs the job, so it
    cannot tell a dependency that is missing from one that is present and
    broken -- and that is a property of a precondition check, not a gap to
    close. A guard that ran the job to find out would BE the job. "Present and
    failing" belongs to the job itself, which is where tls13_handshake_devtest
    puts it: exit 2, with the tool's own stderr quoted. Two mechanisms because
    there are two findings. Do not "fix" this one by making it execute things.

    WHEN IN DOUBT, DO NOT SKIP. The failure this guard adds is SILENT and the
    failure it removes is LOUD, so the default has to lean toward the loud one.
    An unevaluable path (a -Fu the shell computes) is an unknown path, not an
    absent one, and the tempting answer -- treat unknown as absent -- converts
    a red that someone reads into a skip that nobody does.
    """
    # A shell comment line (make -n echoes recipe comments) runs nothing, so
    # a path its prose mentions is not a requirement. Skipping a job over one
    # is a FALSE SKIP, and this docstring says which direction that costs.
    lines = [ln for ln in job.lines if not ln.lstrip().startswith("#")]
    for ln in lines:
        for inc in _DASH_I_RE.findall(ln):
            if not os.path.isdir(inc.rstrip("/")):
                return (inc, _pkg_for(inc))
        if _XVFB_RE.search(ln) and not shutil.which("xvfb-run"):
            return ("xvfb-run on PATH", "xvfb")
    if not fallback_roots:
        return None
    for src in lines:
        for tok in src.split():
            if not tok.endswith(".pas"):
                continue
            path = os.path.join(REPO, tok)
            if not os.path.exists(path):
                continue
            try:
                with open(path, encoding="utf-8",
                          errors="replace") as f:
                    text = f.read()
            except OSError:
                continue
            srcdir = os.path.dirname(tok) or "."
            extra = _job_unit_dirs(job)
            if extra is None:
                return None
            for m in _USES_RE.finditer(_strip_pascal_comments(text)):
                for name in (u.strip() for u in m.group(1).split(",")):
                    if not name or not re.match(r"^[A-Za-z_]\w*$", name):
                        continue
                    if _in_tree_unit(name, srcdir, extra):
                        continue
                    # The compiler expresses in-tree roots (lib/rtl/, ...)
                    # and absolute ones in the same call, so a relative root
                    # is repo-relative and must be joined -- otherwise it is
                    # resolved against the CWD and never found, and the guard
                    # skips a job whose unit is sitting in the tree.
                    cand = [r if os.path.isabs(r)
                            else os.path.join(REPO, r)
                            for r in fallback_roots]
                    cand = [os.path.join(r, name + ".h") for r in cand]
                    if any(os.path.exists(c) for c in cand):
                        continue
                    # Name the root that WOULD have supplied it -- the bare
                    # /usr/include/ arm is where every unresolved unit lands
                    # and naming it would send the reader after the wrong
                    # package. Prefer a root a package map recognises.
                    named = ([c for c in cand if _pkg_for(c)] or cand)[-1]
                    return (named, _pkg_for(named))
    return None


def apply_host_lib_skips(jobs):
    """-> the number skipped. Ordered after the CPU and emulator guards for the
    same reason those are ordered after the corpus one: a job already skipped
    has a reason and the FIRST reason is the actionable one."""
    roots = uses_fallback_roots()
    if not roots:
        print("testmgr: WARNING — the `uses` fallback root could not be read "
              "from compiler/pasparser_proc.inc, so the dev-library guard is "
              "checking only -I paths and xvfb. That is the guard losing its "
              "aperture, not a clean tree.", flush=True)
    n, seen = 0, {}
    for j in jobs:
        if j.status == "skip":
            continue
        need = missing_dev_requirement(j, roots)
        if not need:
            continue
        what, pkg = need
        j.status = "skip"
        j.skip_reason = (
            SKIP_HOST_DEV_ABSENT +
            " %s — this box does not have it, so "
            "the job cannot pass here and a red would be a statement about "
            "the box rather than about the tree%s"
            % (what, "; install %s" % pkg if pkg else ""))
        seen[pkg or what] = seen.get(pkg or what, 0) + 1
        n += 1
    if n:
        print("testmgr: %d job(s) SKIPPED — absent host dev dependencies (%s). "
              "That is coverage this box is not providing, not a verdict on "
              "the tree."
              % (n, ", ".join("%s x%d" % (k, v)
                              for k, v in sorted(seen.items()))), flush=True)
    return n


CORPUS_ROOTS = [
    (CORPUS_RE, "library_candidates",
     "tools/install_lib_candidates.sh %s"),
    # Matched BARE, with no leading boundary of any kind: the path arrives
    # glued to its flag as `-Fuexternal/synapse`, so the preceding character is
    # a word char and both `\bexternal` and `[^\w]external` fail — each leaving
    # every affected job FAILED instead of skipped. A false positive here (a
    # directory literally named `...external/`) costs a SKIP, which this file
    # announces loudly, so the permissive direction is the safe one.
    (re.compile(r"external/([A-Za-z0-9_.+-]+)"), "external",
     # Was "these are NOT fetchable by script — clone each into external/".
     # FALSE, and false from the day it was written (2026-08-14):
     # tools/install_externals.sh has fetched synapse since 2026-06-07. The
     # cost was not a wrong sentence -- it was that Track B's gate was
     # unrunnable in a fresh clone with no trail back to the one command that
     # fixes it. The fetcher was never missing; it was undiscoverable, and this
     # message is what hid it.
     #
     # A true statement about the wrong subject, again: "not fetchable" is true
     # of a tree nothing fetches, and this asserted it of EVERY tree under the
     # root. So the hint is now per-TREE, not per-root -- see CORPUS_FETCHERS.
     "clone into external/ by hand: %s"),
]
# Per-TREE fetch commands, consulted before the per-root hint above. A root-level
# hint necessarily flattens its members: it must say one thing about trees whose
# provenance differs, and the safe-sounding wording ("not fetchable") is the one
# that silently costs the most, because it tells a reader to stop looking.
#
# Add a tree here the moment something can fetch it. A missing entry degrades to
# the root hint, which is honest -- it says clone it yourself, which is what you
# do when nothing automates it.
CORPUS_FETCHERS = {
    ("external", "synapse"): "tools/install_externals.sh",
}
# A recipe line that tests for its own corpus path before using it handles the
# absence itself (prints SKIP, exits 0), so it must NOT drag the whole job into
# a skip: jobs bundle several sources, and the stb probe shared one with the
# b207 non-compound-switch/Duff's-device regression — a test with no corpus
# dependency at all, which consequently had not run on any watcher host since
# the probe was appended next to it.
CORPUS_GUARD_RE = re.compile(r"\[\s+-[a-z]\s+library_candidates/")

# private per-run substitute for the recipes' literal /tmp/ paths (see
# Job.script); created in main(), world-unreadable is not needed — /tmp
# hygiene only, the OS reaps it
# Sampled once, at run START, and read again by whatever ends up writing a
# report -- including the INFRA path, which has no report to hang it on.
HEADROOM = {}
RUN_TMP = "%s/testmgr-scratch-%d" % (TESTTMP, os.getpid())
# Where every JOB's own temp files go -- see the TMPDIR pin in BASE_ENV_KEEP.
# Inside RUN_TMP so it inherits both teardowns already guarding that directory:
# drop_run_tmp() at exit, and sweep_orphan_tmp()'s pid-keyed reclaim, which is
# the one that survives the SIGKILL testmgr routinely sends its own jobs.
JOB_TMP = os.path.join(RUN_TMP, "tmp")
def repo_tree_state():
    """A short identity for the SOURCE TREE a run is testing against.

    HEAD plus a digest of the working-tree status, so it moves for a pull, a
    rebase, a commit AND an uncommitted edit — all four of which change what
    tools/compiler_srchash.sh reads. Returns "" when git cannot answer, so the
    caller compares two blanks and stays silent rather than warning about a
    tarball checkout.

    Deliberately NOT a content hash of compiler/**: this runs twice per tier and
    has to be cheap, and the question is "did the input move", not "how".
    """
    try:
        head = subprocess.run(["git", "rev-parse", "--short=12", "HEAD"],
                              cwd=REPO, capture_output=True, text=True,
                              timeout=10)
        if head.returncode != 0:
            return ""
        st = subprocess.run(["git", "status", "--porcelain", "--", "compiler", "lib"],
                            cwd=REPO, capture_output=True, text=True, timeout=20)
        dirty = hashlib.sha256((st.stdout or "").encode()).hexdigest()[:8]
        return "%s+%s" % (head.stdout.strip(), dirty)
    except Exception:
        return ""


# The run's OWN copy of the compiler. `compiler/pascal26` is a single mutable
# path and a prerequisite of every test target, so any unrelated make (a
# `make pxx-debug` for a gdb build, say) can replace it mid-run: observed
# 2026-08-01 nine minutes into a test-nilpy, earlier jobs on the old binary and
# later ones on the new. Jobs run against this snapshot instead, which makes a
# concurrent rebuild structurally harmless rather than a discipline problem —
# and makes provenance exact, since the run owns the bytes it tested.
#
# A COPY, not a hardlink. The hardlink trick needs the build to rename into
# place (new inode, old bytes kept alive by the link). Measured on this box it
# does NOT: `mv $(BUILD_COMPILER) $(COMPILER)` crosses from tmpfs to ext4, so
# coreutils falls back to copy+unlink and writes the EXISTING destination inode
# in place — inode 270865 before and after a real rebuild. A hardlink would
# therefore have tracked the rebuild instead of pinning the old bytes, and a
# reader can transiently see a half-written binary.
# In a `compiler/` subdir, not flat in RUN_TMP: the compiler anchors its unit
# search at ExeDir/../lib/rtl, so the snapshot has to reproduce the repo's
# shape to be usable from a job that changes directory. See snapshot_compiler().
RUN_COMPILER = os.path.join(RUN_TMP, "compiler", "pascal26")
# `./compiler/pascal26` but never `./compiler/pascal26-managed` / `-debug`.
#
# THE WHOLE RELATIVE PREFIX, not a suffix of it. This was
# `\./compiler/pascal26(?![-\w])`, unanchored on the left, and
# `../../compiler/pascal26` CONTAINS `./compiler/pascal26` at offset 4 -- so the
# leading `..` survived the substitution and the row was rewritten to
# `.././tmp/testmgr-<id>/compiler/pascal26`, a path that does not exist.
# RUN_COMPILER is absolute, so consuming the entire prefix is correct from any
# CWD, which is what makes this a pattern change rather than a CWD calculation.
#
# ONE ROW IN THE TREE SPELLS IT THAT WAY and it is deliberate:
# `cd test/libmanifest && ! ../../$(COMPILER) unitalias_no_row.pas ...` compiles
# a unit from INSIDE its own directory, which is the entire point of that test.
# It must not be respelled to suit this regex.
#
# THE FAILURE WAS SILENT IN BOTH DIRECTIONS, which is why it cost two sessions:
# the row carries a leading `!`, so the missing binary made the compile step
# EXIT 0 and PASS while writing a log whose only content was `No such file or
# directory`; the next row is a bare `grep -q` for a note that is therefore
# absent, and `grep -q` prints nothing when it fails. Net effect:
# test_libmanifest RED under testmgr, GREEN under gate.sh quick and bare make,
# with a 0-byte job log. bug-t-testmgr-rewrites-a-relative-compiler-path-into-a-nonexistent-one
#
# AND IT DOES NOT MOVE `pin_built`, contrary to what that ticket predicted.
# The same constant decides Job.pin_built via `not COMPILER_PATH_RE.search()`,
# and the ticket reasoned that a `../../` row does not match today and would
# start to. It DOES match today -- matching a suffix of the prefix is precisely
# why it mangles the path -- so `bool(search)` is unchanged. Measured over all
# 42 tier targets and 5987 recipe lines naming compiler/pascal26: exactly ONE
# line's substitution result moves (the libmanifest row), `bool(search)` moves
# on ZERO lines, and ZERO lines lose a substitution they had. Asserted in
# tools/testmgr_compiler_path_devtest.py so the invariant is a guard and not
# this paragraph.
COMPILER_PATH_RE = re.compile(r"(?<![\w.-])(?:\.{1,2}/)+compiler/pascal26(?![-\w])")
# A recipe line invoking the PINNED stable binary (as opposed to a
# HEAD-built one). Paired with COMPILER_PATH_RE to decide Job.pin_built.
PINNED_INVOKE_RE = re.compile(
    r"stable_[A-Za-z0-9_]+/[A-Za-z0-9_.-]+/(?:pinned|latest)")
# How long a finished run's per-job log dir survives for post-mortem. Reports
# cite these paths, so they outlive the run — but not indefinitely (see
# sweep_orphan_tmp; /tmp is a tmpfs on the watcher box).
LOGDIR_KEEP_SECS = 24 * 3600
# ...and a hard cap on how many, so a busy night cannot fill /tmp inside the age
# window. Newest kept; a report older than this is triaged from git, not /tmp.
LOGDIR_KEEP_MAX = 40
# ...and a budget in the unit that actually ran out. THE COUNT BOUND ABOVE IS
# NOT A BOUND ON INODES, because a log dir's inode cost varies by two orders of
# magnitude with the TIER that produced it. Measured 2026-09-10: plexus runs
# quick tiers and its 41 log dirs held 67 files each -- 2,747 inodes total,
# nothing. seven runs fulls, ~9,070 files each: the SAME bound of 40 dirs is
# ~190,000 inodes, 18% of that box's 1,048,576-inode tmpfs, held permanently and
# entirely within budget.
#
# So this family was never leaking. It was sitting at its ceiling, and the
# ceiling was priced in dirs by a comment that costed it in bytes ("128 dirs /
# 392 MB observed"). Bytes were the binding resource when it was written and
# inodes are the binding resource on a tmpfs, and a bound cannot see a resource
# it is not denominated in -- the same mistake, one layer down, as a disk guard
# that reads only f_bavail.
LOGDIR_KEEP_INODES = 60000
# Scratch from the ENDLESS idle paths (bench rounds, fuzz rounds). They carry no
# pid, so age is the only liveness proxy — generous enough that a long bench
# round in flight is never reaped out from under itself.
IDLE_KEEP_SECS = 2 * 3600

# A whole /tmp path token — including the bare DIRECTORY form.  The old plain
# str.replace of "/tmp/" missed `LD_LIBRARY_PATH=/tmp`, so recipes that built a
# .so into /tmp/libfoo.so (rewritten into private scratch) then pointed the
# loader at /tmp (not rewritten) could not find their own library.  Those jobs
# only passed on boxes where a stale /tmp/libfoo.so from an earlier serial
# `make` happened to survive; on a freshly booted box they were red.
# The lookahead keeps /tmpfoo and /tmp.bak alone.
TMP_RE = re.compile(TESTTMP_RE + r"(?![\w.-])(?:/[A-Za-z0-9_.+-]+)*")

# make_dry_run()'s three, hoisted to module scope beside TMP_RE. They share its
# reason for existing (the literal prefix as it appears in `make -n` output) and
# were unreachable to a guard while they were locals -- which is how four
# expressions came to hardcode the same assumption with only a comment holding
# them together. Constants either way; nothing depends on rebuilding them.
DRY_TMP_RE = re.compile(TESTTMP_RE + r"/[A-Za-z0-9_./+-]+")
DRY_SO_PROD_RE = re.compile(r"-o\s+" + TESTTMP_RE + r"/\S+\.so\b")
DRY_LOADER_DIR_RE = re.compile(r"LD_LIBRARY_PATH=" + TESTTMP_RE + r"(?![\w./-])")


def pinned_tmp_paths(lines):
    """Literal /tmp paths hardcoded inside the SOURCES a job compiles.

    A source that bakes an absolute path into the binary — an `external
    '/tmp/libfoo.so'`, or a program that opens '/tmp/thing.db' by name — means
    the recipe line that builds or seeds that file must keep writing THERE.
    Rewriting only the recipe side would point the two halves at different
    files.  Everything else in the job still gets privatized.

    Reads the sources named by the recipe (Job.src is a truncated display
    string, so it cannot be used here).

    The `external '/tmp/liblazycasing.so'` case this was written for is GONE
    (test_c_lazycasing.pas and test_c_argspill.pas now name a bare soname and
    let LD_LIBRARY_PATH find it), so do not go looking for it.  What survives is
    the runtime kind: measured 2026-08-13, 63 distinct /tmp paths are hardcoded
    across 40 compiled sources, and only 3 are also named in the Makefile.

    NOTE what that means for isolation, because it is the opposite of what this
    function's existence suggests: the other 60 are opened by the test BINARY at
    runtime, so they are not privatized either — nothing rewrites a compiled-in
    string.  Two concurrent runs on one box therefore SHARE those files even
    under testmgr (e.g. test/test_nilpy_sqlite_crud.npy's
    /tmp/test_nilpy_sqlite_crud.db).  Tracked in the Track A ticket
    chore-makefile-testtmp-parameterize under "Residual"; this rewrite covers
    recipes, not sources.
    """
    out = set()
    for path in SRC_RE.findall("\n".join(lines)):
        try:
            with open(os.path.join(REPO, path), errors="replace") as f:
                out.update(TMP_RE.findall(f.read()))
        except OSError:
            continue
    return {p for p in out if p != TESTTMP}


class Job:
    def __init__(self, target, index, lines):
        self.target = target
        self.index = index
        self.lines = lines
        self.cls = classify(lines)
        # exclusive resources: two xvfb-run jobs race on the same X display
        self.resources = {"xvfb"} if "xvfb-run" in "\n".join(lines) else set()
        self.name = "%s#%02d" % (target, index)
        self.src = extract_src(lines)
        self.deps = []            # jobs that must PASS before this launches
        self.proc = None
        self.t0 = self.t1 = None
        self.timeout = None       # set after calibration
        # True when this run granted the one-off budget raise a job with no
        # trusted metrics may have (see UNPROVEN_ESCALATIONS). Read by
        # learn_timeout() to spend the grant rather than record our own budget
        # as the job's duration.
        self.escalated = False
        self.status = "queued"    # queued|running|pass|fail|timeout|skipped|skip
        # WHY this job skipped, in the job's own terms. "" while it has not.
        #
        # A skip is PASSLIKE -- PASSLIKE = ("pass", "skip") -- so it costs a run
        # nothing and shows up nowhere a verdict is read. The full-tier sweep of
        # 2026-08-26 skipped every conformance shard and every real-program
        # corpus, ~50 of 3081 jobs, and reported in the vocabulary of a run that
        # covered all of them. `unreached` already exists for the jobs a
        # teardown never decided, with exactly this reasoning in its comment;
        # skips were the case that got missed, and they are the worse one,
        # because a skipped job is not merely undecided -- it is scored as fine.
        self.skip_reason = ""
        self.logpath = None
        # Index into self.lines of the recipe line the job was executing when
        # it stopped -- see script(). None until read back from the marker
        # file, and None forever for a job that never launched.
        self.step_i = None
        self.requeued = False
        self.attempts = 0         # launch count; retriable classes may re-run
        self.flaky = False        # failed at least once, then passed on retry
        self.sel = None           # stable selector; set by assign_selectors()
        # Builds ONLY with $(PXX_STABLE), never with a HEAD-built compiler.
        # Such a job is immune to compiler/** changes until the pin moves --
        # see the report JSON's pin_built and twatch.pin_immune().
        body = "\n".join(lines)
        # Two ways to know: the recipe names the pinned path itself, or the
        # target is one we know builds against $(PXX_STABLE). The second half
        # is not redundant -- a job whose recipe is `make demos` shells out,
        # so the pinned path lives one level down in the Makefile and the
        # regex reads the WRAPPER rather than the work. Either way, an
        # explicit HEAD-compiler invocation in the body still wins: that job
        # is not pin-immune whatever its target is called.
        self.pin_built = bool(
            (PINNED_INVOKE_RE.search(body) or self.target in PIN_BUILT_TARGETS)
            and not COMPILER_PATH_RE.search(body))
        # advisory: reported, ticketed by twatch, but NOT part of the gate —
        # its failure does not turn the run RED or change the exit code.  For
        # coverage of paths nothing day-to-day depends on (the FPC cold-start
        # seed), where a red is a notice to the owning track, not a stop-work.
        self.advisory = False
        self.est_mem = CLASSES[self.cls]["est_mem"]   # refined from metrics
        self.exp_dur = None       # learned expected duration (scaled secs)
        self.exp_cores = 1.0      # learned cpu cores actually used
        self.peak_rss = 0         # observed this run (session-wide)
        self.cpu_sec = 0.0        # observed this run (incl. reaped children)

    def script(self):
        # Emulate make exactly: each logical recipe line is judged by ITS
        # overall exit status (last command) — no `set -e`, which would abort
        # mid-line on intermediate nonzero rc (`bin; test "$?" = "20"`).
        #
        # All literal /tmp/ paths are rewritten into this run's PRIVATE
        # scratch dir: recipe temp names are fixed (/tmp/pascal26-next, ...),
        # so two testmgr runs on one box — a dev gate and the watcher, say —
        # would interleave in each other's self-host chains and corrupt both
        # (observed 2026-07-08: fixedpoint byte-diff with a clean tree).
        # Rewrite happens ONLY here at execution; job.lines stays verbatim
        # for reports, and a human running the printed repro in plain /tmp
        # is fine — they're not racing themselves.
        #
        # EXCEPT paths a compiled SOURCE hardcodes: we cannot rewrite the
        # source, so a recipe line that seeds such a file must keep writing
        # where the binary will look.  Leave exactly those literals in real
        # /tmp, privatize everything else — and see pinned_tmp_paths() for why
        # that leaves a real shared-file window open rather than closing one.
        # (Track C's bug-test-hardcoded-tmp-so-path retired the `external
        # '/tmp/lib*.so'` variant this was originally written for.)
        pinned = pinned_tmp_paths(self.lines)
        parts = ["cd %s || exit 1" % shlex.quote(REPO)]
        # WHICH LINE the job was on when it died. A job is one shell script of
        # up to ~200 recipe lines spanning several lanes' files (lib-test#00 is
        # 198 lines and 39 sources), and everything downstream -- the stub slug,
        # the `track:` guess, the human reading it -- was derived from the
        # job's FIRST source, which is related to the failure only by ordering.
        # bug-t-a-job-named-after-its-first-source-file-cannot-name-its-failing-step.
        #
        # A marker file rather than a marker printed into the log: the log is
        # what job_reason() and diagnostic_lines() read, and salting it with
        # harness output would put our own lines in front of the error we
        # spent two tickets learning to surface. The write happens BEFORE each
        # line, not on failure, so it also names the line a TIMEOUT was
        # sitting in -- the case where the log says least.
        stepf = (self.logpath + ".step") if self.logpath else None
        for i, ln in enumerate(self.lines):
            if ln.strip().startswith("#"):
                continue                      # recipe comment: shell no-op
            if stepf:
                parts.append("echo %d > %s" % (i, shlex.quote(stepf)))
            # ...and NEVER the repo's own path. The privatizing rewrite keys on
            # a literal TESTTMP prefix, so when the CHECKOUT itself lives under
            # /tmp -- a scratch worktree, a CI clone, the pinned-sha worktree a
            # diagnostic sweep should be run from -- a recipe line embedding an
            # absolute repo path is rewritten into the scratch dir and the job
            # dies with `cannot read input file:
            # /tmp/testmgr-scratch-NNN/<the rest of the repo path>`. Measured on
            # seven 2026-08-31: test-smoke#24 failed exactly that way in two
            # instrumented sweeps, and it reads as a compiler defect, not as the
            # harness eating its own repo path.
            #
            # REPO is never a temp file by definition, so excluding it can never
            # reintroduce the cross-run collision this rewrite exists to stop.
            body = TMP_RE.sub(
                lambda m: m.group(0) if (m.group(0) in pinned
                                         or m.group(0).startswith(REPO))
                else RUN_TMP + m.group(0)[len(TESTTMP):], ln)
            # point every invocation at the run's snapshot (see RUN_COMPILER)
            if os.path.exists(RUN_COMPILER):
                body = COMPILER_PATH_RE.sub(RUN_COMPILER, body)
            # SUBSHELL, not a brace group: make gives every recipe line its own
            # shell, so a line's `cd` cannot reach the next one.  A brace group
            # let it — test-nilpy's `cd test/nilpy_units/pkgcorpus && ...`
            # (whose compile hides behind the cd, so COMPILE_RE does not split
            # a job there) moved the cwd, and the NEXT line's
            # `diff -u test/test_nilpy_package_imports.expected -` then failed
            # with "No such file or directory" — reported against the
            # unrelated test that happened to open the job.
            # bug-t-a-recipe-lines-cd-leaks-into-the-next-line
            parts.append("(\n%s\n) || exit $?" % body)
        return "\n".join(parts) + "\n"


# repo-relative source files a job touches — the human answer to "which test
# IS test-core#601?" without mapping job numbers back to Makefile lines
SRC_RE = re.compile(r"\b(?:test|lib|examples|tools|compiler)/[A-Za-z0-9_./+-]*"
                    r"\.[A-Za-z0-9]+\b")


# --- why a red job is red -------------------------------------------------
#
# bug-t-a-red-job-records-no-reason. tstate records a failed job as the bare
# string "fail" -- and `tools-devtest#00` alone runs 46 guard scripts, so "fail"
# names one of 46 without saying which. Triaging a cascade then means re-running
# the job, and if the cause was environmental or has since been fixed, the
# re-run answers a different question than the one that was asked.
REASON_MAX = 400          # chars kept per red job. tstate is committed to git.
STEP_LINE_MAX = 300       # ...and the failing recipe line, same reason
REASON_TAIL_BYTES = 8192  # of the log read to find them
REASON_LINES = 6          # substantive lines, at most

# The run's scratch dir is pid-keyed (RUN_TMP), so an unscrubbed path changes on
# every run and dirties tstate even when nothing else moved. Same literal /tmp
# prefix the four regexes in make_dry_run() key off -- see the note there.
_REASON_TMP_RE = re.compile(TESTTMP_RE + r"/[A-Za-z0-9_./+-]+")
# The last line of nearly every failing log, and it carries nothing the job's
# status and name do not already say. Keeping it would give every job the same
# reason, which is the current defect wearing a longer string.
_REASON_NOISE_RE = re.compile(
    r"^(?:make(?:\[\d+\])?: (?:\*\*\*|Leaving directory|Entering directory)"
    r"|Makefile:\d+: recipe for target\b)")

# --- the error the tail cannot reach -------------------------------------
#
# job_reason() takes the log's tail, for the reason its docstring gives: a
# signature list goes stale silently, a tail is true for every shape. That
# argument survives here untouched -- what follows only ADDS a line, and only
# when the tail carries no error text of its own.
#
# The case that forced it (2026-08-30, fpc-bootstrap on plexus AND seven):
# `fpc compiler/compiler.pas` emits 960 warnings and 238 notes. The six lines
# the tail kept were three warnings that PASSING builds emit too, FPC's
# "There were 1 errors compiling module" summary, "Compilation aborted", and
# the driver's exit code. The reason named an error and did not contain it,
# and the log lives on the watcher's clone where no reader of tstate can go.
#
# For any compile job that warns in volume, the tail IS warnings and the error
# is out of frame by construction. That is not a shape the tail covers badly;
# it is one it cannot cover at all.
REASON_ERROR_SCAN_BYTES = 1 << 20   # read this much of the end looking for it
REASON_ERROR_MAX = 200              # ...and never let one line eat the budget

_REASON_ERROR_RE = re.compile(
    r"(?:^|[\s:])(?:Error|error|ERROR|Fatal|FAILED|Assertion|"
    r"Segmentation fault|undefined reference|panic:)\b")

# Lines that MATCH the signature above and say nothing. Without this the
# fpc-bootstrap case still fails: its tail contains
# `Error: /usr/bin/ppcx64 returned an error exitcode`, so "the tail already
# shows an error" would be true and the scan would never run. A driver
# reporting that its child failed is not a diagnosis -- it is the exit code
# with a prefix.
_REASON_ERRORLESS_RE = re.compile(
    r"(?:returned an error exitcode"
    r"|There were \d+ errors? compiling"
    r"|^Fatal: Compilation aborted"
    r"|^make(?:\[\d+\])?: \*\*\*.*Error \d+"
    r"|^Error \d+$)")


def substantive_error(line):
    """Does this line say WHAT went wrong, rather than THAT something did?"""
    return bool(_REASON_ERROR_RE.search(line)
                and not _REASON_ERRORLESS_RE.search(line))


# A run's jobs, minus the ones that produced no verdict. Extracted for the
# same reason report_job() was: the report OUTLIVES the run, so what it omits
# deserves a guard that does not need a full tier to reach it.
#
#   queued/skipped -- never launched (a dep failed, or the run ended first)
#   carried        -- the carried dict supplies this job's real verdict
#   interrupted    -- launched, then killed by teardown(); judged by nothing
#
# All four are omitted rather than emitted with an honest status because
# twatch's merge treats anything outside PASSLIKE as red, so any status it does
# not already know would arrive as a NEW-RED. Omitting lets the merge keep the
# job's PREVIOUS verdict, which is the truthful answer for work this run did
# not decide.
NO_VERDICT = ("queued", "skipped", "carried", "interrupted")


def reportable(jobs):
    return [j for j in jobs if j.status not in NO_VERDICT]


def report_job(j):
    """One job's entry in the report JSON.

    Extracted from main() so it can be guarded directly; the report is the only
    thing about a run that OUTLIVES the run, so its shape deserves a test that
    does not need a full tier to reach it.
    """
    step_i, step_line = (failed_step(j) if j.status in ("fail", "timeout")
                         else (None, ""))
    return {"name": j.name, "cls": j.cls, "src": j.src,
            "sel": j.sel or j.name,
            # Does this job build EXCLUSIVELY with the pinned binary? testmgr is
            # the only thing that knows -- it has the expanded recipe -- and a
            # consumer that has to re-derive it would have to re-run `make -n`.
            # twatch uses it to refute a bisect: a pin-built job cannot be
            # broken by a commit that only touches compiler/** or tools/**,
            # because the bytes that compiled it did not move.
            "pin_built": j.pin_built,
            "advisory": j.advisory,
            "status": j.status,
            # Only for reds -- see job_subject(). "" for everything else, which
            # reads as "undeclared", never as "not float".
            "subject": job_subject(j) if j.status in ("fail", "timeout") else "",
            # WHICH recipe line went red, and what IT names -- not what the job
            # names. Present on every job so a consumer tests a field rather
            # than inferring from absence, but only FILLED for a red: a passing
            # job has no failing step, and `step_i: null` says exactly that.
            #
            # `step_src` is the routing evidence. It is the failing line's own
            # sources and nothing else -- deliberately "" rather than the job's
            # `src` when the line names no file, because falling back to the
            # job's sources is the bug this exists to fix, not a safety net.
            "step_i": step_i,
            "step_line": " ".join(step_line.split())[:STEP_LINE_MAX],
            "step_src": step_sources(step_line),
            # THE SAME LINE SET `step_i` INDEXES INTO, which it was not.
            # Job.script() writes `i` from `enumerate(self.lines)` -- every
            # line, comments included, because skipping them would break
            # failed_step()'s `lines[i]`. This counted only the NON-comment
            # lines, so the numerator indexed one set and the denominator
            # measured another and the citation read `line 35 of 10 of the
            # job's recipe`. A number that cannot be true, in exactly the
            # field a reader uses to locate the step -- and it does not read
            # as broken, it reads as "near the end".
            # len(), so the pair can only ever disagree if script() stops
            # numbering the same list. Asserted in testmgr_report_devtest.py.
            "step_n": len(getattr(j, "lines", None) or []),
            "flaky": j.flaky,
            "attempts": j.attempts,
            # `is not None`, not truthiness: the unset sentinel is None
            # (Job.__init__), and a monotonic clock reading of exactly 0.0 is a
            # legal timestamp that the truthy test silently reported as a
            # zero-duration job. Unreachable in practice -- time.monotonic() is
            # uptime -- which is precisely why it would have survived to bite
            # someone who reused this on a clock that does start at zero.
            "dur": round((j.t1 - j.t0), 1) if j.t0 is not None and j.t1 is not None else 0.0,
            # The BASELINE the duration is meaningless without. testmgr learns
            # this EWMA per job and has always used it for the console notes
            # ("SLOW (expected 40.0s)"), but it never left the terminal -- so a
            # consumer reading the report saw "dur": 361.0 with nothing to
            # compare it against and could not tell contention from normal.
            # That is how a Makefile-inner timeout stays invisible even when its
            # cost is right there in the JSON
            # (bug-t-makefile-inner-timeouts-are-invisible-to-testmgrs-contention-logic).
            #
            # None, never 0.0, when the job has no learned duration yet: "we
            # have not measured this job before" and "we expect it to take no
            # time" are opposite claims, and a consumer computing dur/exp_dur
            # must be made to handle the first rather than silently divide.
            "exp_dur": round(j.exp_dur, 1) if j.exp_dur else None,
            "mem": j.peak_rss, "cpu": round(j.cpu_sec, 1),
            # `log` is a path on THIS box in a temp dir the OS reaps; a consumer
            # that keeps the report cannot read it later. `reason` is the part
            # that has to survive.
            # A SKIP carries its own reason, not "". Excluding skip here is what
            # made the 2026-08-26 sweep unable to say why any of ~50 jobs --
            # every conformance shard, every real-program corpus -- did not run.
            # `job_reason` is the red-log tail and is meaningless for a job that
            # never failed; `skip_reason` is recorded where the skip happened.
            "reason": (j.skip_reason if j.status == "skip"
                       else "" if j.status == "pass"
                       else job_reason(j)),
            "log": j.logpath}


def job_reason(job):
    """A bounded, git-stable account of what a red job printed. "" if unknown.

    Deliberately the log TAIL rather than a pattern match: a signature list goes
    stale silently and then reports nothing for the failure shapes it has not met
    yet, which is the same "records that it failed, discards why" this exists to
    end. What the job printed last is true for every shape, including the ones
    nobody has seen.

    An empty return means the log is gone or unreadable, and reads that way --
    it is never a claim that the job failed for no reason.

    That argument still holds, and the tail is still what this returns. What it
    did not cover: a log whose tail is WARNINGS. `fpc compiler/compiler.pas`
    emits 960 of them, so when it failed on two hosts on 2026-08-30 the six
    lines kept were three warnings a passing build emits too plus three lines
    saying an error had happened, without saying which. Not a shape the tail
    covers badly -- one it cannot cover at all, since the error is out of frame
    whenever more than REASON_LINES lines follow it.

    So: keep the tail exactly, and when it contains no substantive error line,
    prepend the last one found above it. A signature list that goes stale can
    then only fail to ADD something -- never to report nothing, which is what
    the paragraph above actually objects to.
    """
    if not job.logpath:
        return ""
    try:
        with open(job.logpath, "rb") as f:
            try:
                f.seek(-REASON_ERROR_SCAN_BYTES, os.SEEK_END)
            except OSError:               # log shorter than the scan window
                f.seek(0)
            window = f.read().decode(errors="replace")
    except OSError:
        return ""
    scanned = [ln.rstrip() for ln in window.splitlines()]
    # The kept lines still come from the last REASON_TAIL_BYTES and nowhere
    # else -- `floor` is that window expressed as a line index, so everything
    # below is the same selection this function has always made. The wider read
    # buys only the SEARCH SPACE below it.
    floor = len(scanned) - len(window[-REASON_TAIL_BYTES:].splitlines())
    # Drop noise from the END only. The same text mid-log can be a sub-make that
    # failed and recovered, and dropping it there would rewrite the story.
    end = len(scanned)
    while end > floor and (not scanned[end - 1].strip()
                           or _REASON_NOISE_RE.match(scanned[end - 1])):
        end -= 1
    start = max(floor, end - REASON_LINES)
    lines = [ln for ln in scanned[start:end] if ln.strip()]
    # NOISE-ONLY IS NOT EMPTY, and conflating them was the first version of
    # this fix. `make: *** [t] Error 1` is a real line that carries nothing the
    # job's status and name do not already say -- job_reason_devtest.py asserts
    # it yields "" and that argument is untouched here. Saying "the step
    # printed nothing" about a log that printed that would be a second false
    # statement in the field this whole change exists to stop lying in.
    # The residual is named in the ticket rather than swept in: a noise-only
    # log still publishes "", and its step is still recoverable from the
    # report's own `step_line`, which twatch renders separately.
    # AND A THIRD CASE FALLS OUT OF THIS, which was NOT the intent and is kept
    # on purpose. When `lines` is empty because the tail is ENTIRELY noise, the
    # old `return ""` short-circuited before the substantive-error scan below,
    # so a log that named its error two lines above `make: *** Error 1`
    # published nothing at all. That is this ticket's own defect in a shape the
    # scan was written to cover and could never reach -- the fpc case it was
    # written for has a tail of WARNINGS, so `lines` was non-empty and the scan
    # ran. Now the noise-only tail falls through to it and reports the error.
    # Asserted in testmgr_red_is_self_describing_devtest.py rather than left as
    # a side effect of where a return moved.
    if not lines and not any(ln.strip() for ln in scanned):
        # THE LOG WAS READABLE AND SAID NOTHING, which is not what "" means
        # here -- this function's own docstring promises "" reads as "the log
        # is gone or unreadable". A red whose log is 0 bytes published that ""
        # and the report's failure-detail block came out empty: the archive
        # recorded that a job went red and could not say what.
        #
        # It is a REAL shape, not a corner: a recipe row asserting with a bare
        # `grep -q` prints nothing at all when it fails, and `grep -q` is
        # correct as a recipe step and silent as the last thing a failing job
        # does. Measured on test_libmanifest across two consecutive runs.
        #
        # So say so, and say what was running -- testmgr already knows, from
        # the `.step` marker script() writes before every line. That marker is
        # also why this is right for a TIMEOUT: it names the line the job was
        # sitting in, which is the case where the log says least of all.
        # Not written into the log itself, deliberately: script()'s own
        # comment refuses to salt the log with harness output, because the log
        # is what this function and diagnostic_lines() read.
        # bug-t-a-failing-grep-q-step-leaves-the-archive-unable-to-say-what-broke
        return empty_log_reason(job)
    # If the tail already diagnoses the failure, it is the whole answer and is
    # left exactly as it was -- this branch is why the change can only ever ADD.
    # Only when it does NOT do we go looking, and then for one line: the last
    # thing above the tail that says what went wrong. Prepended, because it
    # happened BEFORE everything in the tail, so the result stays in log order.
    if not any(substantive_error(ln) for ln in lines):
        for ln in reversed(scanned[:start]):
            if substantive_error(ln):
                lines.insert(0, ln.strip()[:REASON_ERROR_MAX])
                break
    out = _REASON_TMP_RE.sub("$TMP", " | ".join(ln.strip() for ln in lines))
    return out[:REASON_MAX - 1] + "\u2026" if len(out) > REASON_MAX else out


def extract_src(lines):
    seen = []
    for m in SRC_RE.finditer("\n".join(lines)):
        if m.group(0) not in seen:
            seen.append(m.group(0))
    if not seen:
        return ""
    extra = " +%d" % (len(seen) - 2) if len(seen) > 2 else ""
    return " ".join(seen[:2]) + extra


def job_sources(job):
    """Every repo source path a job's recipe names (not the truncated src)."""
    seen = []
    for m in SRC_RE.finditer("\n".join(job.lines)):
        if m.group(0) not in seen:
            seen.append(m.group(0))
    return seen


# ---------------------------------------------------------------- subject --
# WHY A JOB HAS A "SUBJECT" AT ALL
#
# The owner's standing rule is that float accuracy is LOW PRIO BY DEFINITION,
# and `devdocs/progress/float/` implements that by hiding those tickets from
# `ready`/`next`. That governs TICKETS. It does not govern REDS -- and a red job
# is worked at the priority of BEING RED, not at the priority of its subject,
# because nobody triaging a red first asks whether its topic was de-ranked. So a
# last-digit move re-enters the queue at the top through a door the `prio:`
# field cannot reach. Measured: 23 recorded red/fixed events on float-named
# jobs, most recently math_log and pow_matches_cpython in the 2026-08-15/16
# fulls, each worked within a day while their own tickets sat untouched.
#
# The ticket proposed fixing the TRIGGER -- tolerance comparisons, moving tests
# off the gating tiers, or regenerating expectations from ourselves. All three
# change what the tiers assert, and the first two risk the failure this repo has
# spent two days removing: coverage that quietly stops being coverage. This
# fixes the MECHANISM instead, and costs no coverage at all: the red still fires
# at full strength, it just arrives CARRYING ITS SUBJECT, so the triager sees
# "float accuracy, low prio by owner rule" in the same line as the failure.
#
# A wrong label costs a wrong label. A wrongly de-gated test costs a silent hole.
# Those are not comparable, and it is why this shape was chosen over the three
# in the ticket -- which remain available, and are now testable against whether
# the labelling alone was enough.
#
# HOW A JOB DECLARES IT -- self-declaring, never inferred.
#
# A test says what it is about, in its own text:
#
#     # PXX-SUBJECT: float-accuracy        (.npy, .py, shell)
#     { PXX-SUBJECT: float-accuracy }      (.pas)
#     /* PXX-SUBJECT: float-accuracy */    (.c)
#
# Keyed on what the thing DECLARES, not on what it appears to be. An inferred
# subject ("the filename contains 'float'") is the same mistake as exempting a
# job because its recipe invokes xvfb-run: it reads the surface and gets the
# motivating case backwards. test_nilpy_math_domain_errors.npy is the worked
# example -- its name says float, its subject is NaN/Inf handling, and the
# escape rule says a NaN fault must go red at FULL strength. Inference would
# have mislabelled exactly the test that must not be quieted.
SUBJECT_RE = re.compile(r"PXX-SUBJECT:\s*([a-z0-9][a-z0-9-]*)", re.I)
# What a subject MEANS to a triager. The text is the whole point: a bare tag
# would still leave the reader to know the owner's rule.
SUBJECT_NOTE = {
    "float-accuracy":
        "last-digit float accuracy — LOW PRIO by the owner's standing rule "
        "(devdocs/progress/float/README.md); do not let this outrank a "
        "crash, a hang or a wrong-at-scale value. A NaN/Inf fault, a "
        "saturation or a crash in the same file is NOT this and stays "
        "full strength.",
}


def job_subject(job):
    """The subject a job's own sources declare, or "" if none do.

    Read lazily and only for jobs that FAIL: a passing job's subject changes
    nothing, and 3000 file reads per run to label the handful that went red
    would be paying the cost everywhere to get the benefit nowhere.

    Never raises. This runs on the path that REPORTS a failure, so an exception
    here converts one red job into no report at all — strictly worse than the
    thing it was added to improve. A job with no `lines` (a partial stand-in
    built by a caller that only cares about other fields) and an unreadable
    source both degrade to "", which reads as "did not say".
    """
    for src in job_sources(job) if getattr(job, "lines", None) else []:
        try:
            with open(os.path.join(REPO, src), "rb") as f:
                head = f.read(4096).decode("utf-8", "replace")
        except OSError:
            continue
        m = SUBJECT_RE.search(head)
        if m:
            return m.group(1).lower()
    return ""


# --- which STEP of the job went red ---------------------------------------
#
# A job is a script, not a test. `lib-test#00` is 198 recipe lines touching 39
# source files across Tracks A, B, C and T; `test-threads#src:...@2` compiles
# the same Pascal file for four targets and compares four outputs. The job's
# NAME is its first source, and its `src` is every file it mentions -- so both
# describe the job's SUBJECT and neither describes the failure. Three tickets
# were routed to the C lane off `test/crtl_reachability.c` while the red was a
# GTK3 guard in lib/pcl, twenty lines further down the same script.
#
# script() writes the line index to a marker file before running each line, so
# this is a read, not an inference. The index is into `job.lines` verbatim
# (comments included), which is what a reader needs to find it in `make -n`.
def failed_step(job):
    """(index into job.lines, that line's text) — (None, "") if unknown.

    Never raises, for job_subject()'s reason: this runs on the path that
    REPORTS a failure, so an exception here turns one red job into no report
    at all. Unknown is the honest answer for a job that never launched, a
    marker the OS reaped, and a report from a watcher predating this field.
    """
    path = getattr(job, "logpath", None)
    if not path:
        return None, ""
    try:
        with open(path + ".step", errors="replace") as f:
            i = int(f.read(32).strip())
    except (OSError, ValueError):
        return None, ""
    lines = getattr(job, "lines", None) or []
    if not 0 <= i < len(lines):
        return None, ""
    return i, lines[i]


def empty_log_reason(job):
    """What a red publishes when its log is READABLE and EMPTY.

    Never "" -- that spelling is reserved for a log that is gone or
    unreadable, and the whole point here is that those two are different
    findings and were being published as the same one.

    Names the failing step, because a step that printed nothing is exactly the
    case where the step's own text is the entire evidence. `grep -q` is the
    shape that produced this and the command line is what a reader needs: it
    says which assertion failed even though the assertion said nothing.
    """
    i, line = failed_step(job)
    step = " ".join((line or "").split())[:STEP_LINE_MAX]
    if step:
        return ("the failing step printed nothing (empty log) — it was: %s"
                % step)
    return ("the failing step printed nothing (empty log) and the step was "
            "not recorded")


def step_sources(line):
    """Repo-relative sources a single recipe line names, space-joined.

    "" when the line names none -- a `readelf` assertion, a bare binary run.
    That is a real answer and must not fall back to the job's other sources:
    the fallback IS the defect, because the job's other sources are what sent
    three tickets to the wrong lane.
    """
    seen, out = set(), []
    for m in SRC_RE.findall(line or ""):
        if m not in seen:
            seen.add(m)
            out.append(m)
    return " ".join(out[:4])


# A skip whose cause is "this box lacks the corpus" is a COVERAGE HOLE: the job
# would have run anywhere else, and the verdict is narrower than it looks. A
# recipe that guards itself out for its own reasons may be neither -- that is
# the recipe's business, and the harness does not get to decide. So the two are
# counted separately and the second is never silently folded into the first,
# which is what the single hardcoded "(corpus absent)" label did to the FPC
# canary skips for seven weeks.
#
# THE PREFIXES ARE NAMED CONSTANTS AND THE EMITTERS USE THEM, because the
# version that spelled them twice was wrong for as long as it existed. Measured
# 2026-09-06 on `20260906T183724Z-6d04b14-seven.md`: seven skips, three reason
# groups, `skip_holes: 2`. The two counted were `corpus absent:` (one job) and
# `host capability absent:` (one job). The five NOT counted were
# `host dev dependency absent:` — test-core#1819..1822 and #1824, the gtk jobs —
# because the classifier looked for `tool absent:` and the emitter said
# `host tool absent:`, and looked for nothing at all resembling `host dev
# dependency absent:`. Both uncounted emitters print, in their own words, "That
# is coverage this box is not providing, not a verdict on the tree." The
# emitter said hole, the classifier said not-a-hole, and the report printed
# both: "COVERAGE: 2 job(s) DID NOT RUN on this box (of 7 skipped)" three lines
# above a reason list naming all seven.
#
# The undercount is SILENT and always downward, and `skip_holes` is the number
# a pin manifest publishes and a release bar is read against. Nothing errored.
# A second copy of a string list is a name standing in for the thing it names;
# there is now one copy and the emitters reference it.
#
# NOT in this tuple, deliberately: a recipe's OWN `<target>: SKIP` line. That
# is the case the paragraph above is about — the recipe's business, not the
# harness's — and `_self_skipped` returns the whole line, which starts with the
# target name, so it cannot match any prefix here by construction. That is the
# design, not a second instance of this bug. Whether a recipe that self-skips
# for a coverage reason (`gcc oracle not found`) should be able to SAY so is a
# real question and a separate one; it needs a channel from the recipe, not a
# looser match here.
SKIP_CORPUS_ABSENT = "corpus absent:"
SKIP_TOOL_ABSENT = "tool absent:"
SKIP_HOST_TOOL_ABSENT = "host tool absent:"
SKIP_HOST_DEV_ABSENT = "host dev dependency absent:"
SKIP_HOST_CAP_ABSENT = "host capability absent:"
# ...and one that is deliberately NOT a hole, named anyway so the choice is
# visible and a future reader does not have to guess whether it was considered.
# A hole is coverage THE BOX is not providing. An instrumented build is
# coverage THE RUN deliberately excluded: the fixedpoint's premise is void by
# construction under PXXFLAGS, not unsatisfied by this machine, and counting it
# would make every instrumented sweep report a hole it chose.
SKIP_INSTRUMENTED_BUILD = "instrumented build:"

SKIP_HOLE_PREFIXES = (SKIP_CORPUS_ABSENT, SKIP_TOOL_ABSENT,
                      SKIP_HOST_TOOL_ABSENT, SKIP_HOST_DEV_ABSENT,
                      SKIP_HOST_CAP_ABSENT)


def skip_summary(jobs):
    """Skips, counted and grouped by reason. Always a dict, never None.

    Present even when empty, so a consumer tests a field instead of inferring
    from absence -- the same rule `timed_out`/`deadline` are always-present for.
    """
    by = {}
    holes = 0
    hole_jobs = []
    for j in jobs:
        if j.status != "skip":
            continue
        why = j.skip_reason or "(the job did not say)"
        by.setdefault(why, []).append(j.name)
        if why.startswith(SKIP_HOLE_PREFIXES):
            holes += 1
            hole_jobs.append(j.name)
    return {"count": sum(len(v) for v in by.values()),
            "coverage_holes": holes,
            # WHICH jobs did not run, not just how many. The report md has
            # named them all along; the ndjson archive carried only the two
            # counts, so answering "what silently did not run at sha X" needed
            # a join onto the report — and the join is not total: of 156 runs
            # carrying a hole on 2026-08-30, 12 (7.7%) had no report file, and
            # for those the count was all that survived.
            #
            # The precedent is in the same record. `still_red` was added on the
            # argument that an archive naming nothing "cannot answer what was
            # red at this sha without replaying every row before it". A skip
            # hole has that property exactly, and got the opposite call.
            "hole_jobs": sorted(hole_jobs),
            "by_reason": {k: sorted(v) for k, v in sorted(by.items())}}


def job_selector(job):
    """The most durable --job selector for this job.

    Prefer the first source it compiles (stable across renumbering); fall back
    to the positional name for jobs that name no source (a few corpus/prologue
    jobs), which is the best that exists for them.
    """
    # shard names (test-c-conformance#shard0/6, optdiff#shard3/8) are NOT
    # positional indices into a recipe — they are already stable, and they say
    # which shard, which src: cannot.  Keep them.
    if "#shard" in job.name:
        return job.name
    srcs = job_sources(job)
    if not srcs:
        return job.name
    # qualify with the target: the same test/foo.pas is compiled by test-core
    # AND by every cross target, so a bare src: would select all of them.
    return "%s#src:%s" % (job.target, srcs[0])


def assign_selectors(jobs):
    """Give every job a UNIQUE stable selector (job.sel).

    A handful of sources are compiled more than once inside one target (hello.pas
    at different flags, say), so the plain source selector is ambiguous for them
    — and an ambiguous selector would merge two jobs' red/green history into one.
    Suffix those with @1, @2 ... in recipe order.  That still only shifts if the
    number of times THAT source appears in THAT target changes, which is a far
    rarer event than "a test was inserted somewhere above" (the thing that
    renumbers every positional name after it).
    """
    # Ambiguity is about what the selector SELECTS, not just which jobs share a
    # first source: a job that merely mentions records.pas as a secondary source
    # is still matched by src:test/records.pas.  So group by the actual match set.
    srcs = {id(j): job_sources(j) for j in jobs}
    groups = {}
    for j in jobs:
        base = job_selector(j)
        if not base.startswith(j.target + "#src:"):
            continue                          # no source: keeps its name
        path = base.split("#src:", 1)[1]
        groups[base] = [k for k in jobs
                        if k.target == j.target and path in srcs[id(k)]]
    for j in jobs:
        base = job_selector(j)
        grp = groups.get(base)
        if grp is None or len(grp) == 1:
            j.sel = base
        else:
            j.sel = "%s@%d" % (base, grp.index(j) + 1)


def job_selected(job, sel):
    """--job selector: `target#NN` glob, or the STABLE `src:<path>` form.

    `test-core#665` is a positional index into the target's recipe lines, so
    inserting a test renumbers every job after it.  That makes a job number
    useless as a durable name: a ticket filed against test-core#665 pointed at
    a different test by the time it was triaged the same day, and a bisect that
    re-runs "#665" at an older commit is not even running the failing test.
    `src:test/test_c_gtk_window.pas` selects the job that COMPILES that source,
    and survives renumbering — it is what twatch records and bisects on.

    Forms:
      <target>#src:<path>[@N]  — the exact selector twatch records (job.sel)
      src:<path>               — any target that compiles <path>
      <target>#NN              — the positional name (fnmatch); still accepted,
                                 but do not persist it anywhere
    """
    if job.sel and sel == job.sel:
        return True
    target, _, rest = sel.partition("#")
    if rest.startswith("src:"):
        if target != job.target:
            return False
        sel = rest
    if sel.startswith("src:"):
        pat = sel[4:]
        if "@" in pat:
            # an explicit @N names ONE job and we already failed the exact
            # job.sel test above.  Do NOT fall back to matching the bare path:
            # that would quietly select every sibling compile of that source.
            # A stale @N therefore matches nothing, and testmgr says so.
            return False
        return any(fnmatch.fnmatch(s, pat) or s == pat
                   for s in job_sources(job))
    return fnmatch.fnmatch(job.name, sel)


def load_resume(path, tier, compiler_sha):
    """Read a partial job set left by an ABORTED earlier slice of this run.

    Returns (jobs, note): `jobs` are report-shaped dicts whose verdicts may be
    carried into this run, and `note` is a one-line explanation the caller
    PRINTS -- always, including when nothing was carried.

    Saying so out loud is the point. A resume that silently discards every time
    is indistinguishable, from outside, from a resume that works: both end up
    producing a full report eventually, and the broken one merely costs what
    today already costs. That is a mechanism reporting success while doing
    nothing, and the only thing that separates the two cases is a number
    somebody can look at.

    The validity test is the compiler's sha256, not the git sha. Byte-identity
    is a real invariant here rather than a hope -- the compiler is built through
    the self-host fixedpoint at the tested sha before any job runs -- but it
    holds **at the DEFAULT -O level, which is the only level anything builds
    compiler.pas at today**. A tier that ever compiled the compiler at another
    optimisation level would break the invariant quietly, and comparing the
    bytes is what turns that into a discarded partial instead of a wrong
    verdict.
    """
    if not os.path.exists(path):
        return [], "resume: no partial from an earlier slice — running the full tier"
    try:
        with open(path) as f:
            part = json.load(f)
    except (OSError, ValueError) as e:
        return [], "resume: DISCARDED — partial unreadable (%s)" % e
    if part.get("tier") != tier:
        return [], ("resume: DISCARDED — partial is tier %s, this run is %s"
                    % (part.get("tier"), tier))
    was = part.get("compiler_sha256")
    if not was or not compiler_sha:
        return [], ("resume: DISCARDED — no compiler sha256 to compare "
                    "(partial %s, now %s)" % (was and was[:12],
                                              compiler_sha and compiler_sha[:12]))
    if was != compiler_sha:
        return [], ("resume: DISCARDED — compiler rebuilt to different bytes "
                    "(%s -> %s); the partial's results are not attributable "
                    "to this binary" % (was[:12], compiler_sha[:12]))
    # An explicit allow-list, not a deny-list, and that is what makes it safe
    # to carry a "fail": every status here is a JUDGEMENT. A job the previous
    # slice merely killed is "interrupted", never reaches the report, and so
    # cannot arrive here -- but if it ever did, the allow-list would drop it
    # rather than hand carried_red() a red the job never earned.
    jobs = [j for j in (part.get("jobs") or [])
            if j.get("status") in ("pass", "fail", "timeout", "skip")]
    if not jobs:
        return [], "resume: partial carried no decided job — running the full tier"
    return jobs, ("resume: partial accepted — %d job(s) already decided against "
                  "this exact binary (%s)" % (len(jobs), compiler_sha[:12]))


def apply_resume(jobs, carried):
    """Mark resumable jobs `skipped` and return the carried dicts actually used.

    A carried job's ARTIFACTS are gone -- the aborted slice ran in its own
    RUN_TMP and dropped it at exit -- so anything a still-to-run job DEPENDS on
    must be re-run rather than carried, transitively. Getting this wrong would
    not fail loudly; it would run a dependent job against a missing artifact and
    report the result as a normal test failure.
    """
    by_sel = {c.get("sel") or c.get("name"): c for c in carried}
    must_run = {j.name for j in jobs if (j.sel or j.name) not in by_sel}
    grew = True
    while grew:
        grew = False
        for j in jobs:
            if j.name in must_run:
                for d in j.deps:
                    if d.name not in must_run:
                        must_run.add(d.name)
                        grew = True
    used = []
    for j in jobs:
        c = by_sel.get(j.sel or j.name)
        if c is not None and j.name not in must_run and j.status != "skip":
            # NOT "skipped": that status already carries two other meanings --
            # never launched because a dep failed, and torn down by an abort --
            # and both are counted and PRINTED under those names. Reusing it
            # would have made the summary say a carried job was "not run (a job
            # they depend on failed)", which is a true-sounding sentence about
            # the wrong subject.
            j.status = "carried"     # omitted from the report; the carried
            used.append(c)           # dict supplies this job's real verdict
    return used


def live_progress(jobs):
    """(decided, total, pct) for the run's final progress record.

    NOT done_count(): teardown() marks every un-launched job "skipped" and
    done_count() counts those, so an INTERRUPTED run published `done == total`
    at `pct: 100` — a frontend reading progress saw a finished run, and the only
    thing contradicting it was a `verdict` field it had no reason to read.
    Measured 2026-08-19: a full tier preempted after 108 of 2765 jobs reported
    2765/2765. The teardown is right to mark them skipped; counting a job that
    never launched as progress is what is wrong.
    """
    total = len(jobs)
    decided = sum(1 for j in jobs if j.status in ("pass", "fail", "timeout"))
    pct = 100.0 if decided >= total else round(100.0 * decided / (total or 1), 1)
    return decided, total, pct


def carried_red(carried):
    """A carried RED is still a RED.

    The verdict covers the whole TIER, not the slice that happened to run last.
    Without this, resuming would be a way to launder a failure into a green:
    the job that failed was decided in an EARLIER process, so this run's rc
    knows nothing about it, and the report would carry the red job while
    announcing GREEN.
    """
    return any(c.get("status") in ("fail", "timeout") for c in carried)


def classify(lines):
    text = "\n".join(lines)
    if "optdiff.sh" in text:
        return "opt"
    if "compiler.pas" in text or "compiler/compiler.pas" in text \
            or "selfcompile" in text:
        # `selfcompile` matches the FAMILY, not one script — same call as the
        # conformance regex below.
        #
        # DEFENSIVE, not load-bearing today, and worth saying which:
        # tools/selfcompile_odiff.sh does ~200s of work and would be killed at
        # the 90s `unit` timeout as a false red — but the job classes selfhost
        # anyway, because `make -n` expands the $(COMPILER) prerequisite and
        # THAT text contains compiler.pas. So the class is currently correct by
        # accident of the prerequisite, not by anything about the script. This
        # arm makes it correct on purpose, and covers any selfcompile-* tool
        # invoked without that prerequisite in front of it.
        return "selfhost"
    # Any run_<lang>_conformance.sh, not just C's: the Pascal battery
    # (run_pascal_conformance.sh) is the same shape — one script, hundreds of
    # programs, a skip-list — and classing it `unit` would hand a 550-program
    # sweep a 90s timeout and publish the kill as a RED. Matching the FAMILY
    # rather than the one name is the normalise-don't-special-case call: the
    # next frontend's battery is classed right before anyone notices.
    #
    # Matched on COMMANDS, not on comment lines: `make -n` prints a recipe's
    # `@# ...` lines as `# ...`, and this class is the one that REWRITES the
    # job (generate() appends `--shard i/N` to every line). A test-emit-obj
    # comment naming tools/run_c_conformance_esp.sh made that target a
    # "conformance" job, so every pxx line in it received `--shard 0/6` and
    # refused -- six NEW-RED shards at 0a101662f25f for a comment (2026-09-24).
    # Scoped to this arm only: the other arms merely pick a timeout.
    cmd_text = "\n".join(ln for ln in lines if not ln.lstrip().startswith("#"))
    if re.search(r"run_[a-z0-9]+_conformance", cmd_text):
        return "conformance"
    if ("library_candidates" in text or "lua_runner" in text
            or "sqlite" in text or "zlib" in text or "/lua/" in text
            # uforth is a corpus like the others, it just lives outside
            # library_candidates (it is its own repo at $(UFORTH_SRC)), so the
            # path heuristic missed it and it fell through to `unit` — a 90s
            # timeout. That was survivable at 46s; enrolling Gerry Jackson's 13
            # ANS word sets took the job past TEN MINUTES, so testmgr killed it
            # and published a RED that was purely the harness misjudging the
            # class. Same false-red family as the rest of today: a job that did
            # not finish is not a job that failed.
            or "uforth" in text):
        return "corpus"
    # Before the qemu arm: the IDF recipe runs qemu too, and would get its 240s.
    if "esp-idf/export.sh" in text:
        return "esp-idf"
    if "run_target.sh" in text or "qemu" in text:
        return "qemu"
    # A sweep over T's own devtest scripts. Matched on the GLOB the recipe
    # loops over rather than on the target name, for the reason the
    # conformance arm above gives: tools-devtest and tools-devtest-sh are two
    # targets of one shape today and the next one should be classed right
    # before anyone notices.
    # The .py sweep first: it is 15x the .sh one in TIME and it is the one that
    # grows, so a single budget for both is set by the outlier. Order matters --
    # the general arm below still catches a future third sweep.
    if re.search(r"tools/\*devtest\*\.py", text) or "*_devtest.py" in text:
        return "guards-py"
    if re.search(r"tools/\*devtest\*", text) or "*_devtest.py" in text:
        return "guards"
    return "unit"


# ------------------------------------------------------------ generation ---
def make_dry_run(target, overrides=None):
    """The recipe lines `make` would run for `target`.

    `overrides` are VAR=value pairs appended to the command line, which is how
    a target gets sharded without a second copy of its recipe: the uforth shards
    pass a one-element UFORTH_WORDSETS and an empty UFORTH_CORPUS, and make
    expands the same recipe around the narrower list.
    """
    cmd = ["make", "-n", "--no-print-directory", target]
    cmd += ["%s=%s" % kv for kv in (overrides or {}).items()]
    r = subprocess.run(cmd, cwd=REPO, capture_output=True, text=True)
    if r.returncode != 0:
        sys.exit("testmgr: make -n %s failed:\n%s" % (target, r.stderr))
    lines, cont = [], None
    for ln in r.stdout.splitlines():
        if cont is not None:                 # inside a backslash continuation
            cont += "\n" + ln
            if not ln.rstrip().endswith("\\"):
                lines.append(cont)
                cont = None
            continue
        if not ln.strip():
            continue
        if ln.startswith("make[") or ln.startswith("make:"):
            continue
        if ln.rstrip().endswith("\\"):
            cont = ln
        else:
            lines.append(ln)
    if cont is not None:
        lines.append(cont)
    return lines


def split_jobs(target, lines):
    """Group recipe lines into jobs.  A new job starts at a compiler
    invocation that FOLLOWS at least one non-compile line in the current
    group — so compile/compile/compare golden patterns (test-i386 style)
    stay atomic, while compile/check pairs (test-core style) split."""
    groups, cur, cur_has_check = [], [], False
    for ln in lines:
        if SCRIPT_TEST_RE.match(ln.strip()):
            # its own job: compile and check both happen inside the script.
            # Comment lines just above it (`make -n` echoes them) are its
            # description and go with it; a group of nothing but comments
            # would otherwise become a prologue every job waits for.
            # Only the TRAILING run of comments moves: what sits above it
            # (a prologue's setup lines) stays where it was. Moving nothing
            # when the group also held setup left the description in the
            # prologue, and a comment there naming the pinned path made
            # test-core#00 pin_built (testmgr_pin_built_devtest).
            k = len(cur)
            while k > 0 and (not cur[k - 1].strip() or
                             cur[k - 1].strip().startswith("#")):
                k -= 1
            if k > 0:
                groups.append(cur[:k])
            groups.append(cur[k:] + [ln])
            cur, cur_has_check = [], False
            continue
        # A group of nothing but comments is the description of the compile
        # that follows, never a job of its own: split there and the job has
        # no recipe line, so nothing reports its status (twatch devtest 3c).
        # It happened right after a script test, which resets `cur`.
        if COMPILE_RE.match(ln.strip()) and cur and cur_has_check and \
                not all(not l.strip() or l.strip().startswith("#") for l in cur):
            groups.append(cur)
            cur, cur_has_check = [], False
        cur.append(ln)
        if not COMPILE_RE.match(ln.strip()):
            cur_has_check = True
    if cur:
        groups.append(cur)
    # Merge groups that touch the same /tmp scratch file.  A recipe may
    # compile an artifact in one line and consume it many lines later
    # (test-emit-obj builds test_emit_obj_rv.o, then links it after the
    # xtensa block) — the split above puts producer and consumer in
    # DIFFERENT jobs, which have no ordering between them, and a
    # standalone `--job` repro runs the consumer with a fresh scratch dir
    # where the artifact never existed.  Shared scratch file = cross-job
    # dependency = must stay one job.
    #
    # One producer/consumer edge is invisible to a filename scan: a recipe
    # builds /tmp/libfoo.so and a LATER line runs a binary with
    # LD_LIBRARY_PATH=/tmp, naming the library nowhere — the loader finds it by
    # soname.  So the consumer shares no /tmp *filename* with its producer and
    # the two stay in different jobs with no ordering between them (seen
    # 2026-07-12: test-core#555/#556 red on a freshly booted box, green
    # everywhere a stale /tmp/libspill.so from an old serial `make` happened to
    # survive).  Model the loader search path itself as the shared resource:
    # every .so producer and every bare-/tmp LD_LIBRARY_PATH consumer in a
    # target gets a synthetic token, which the union-find below merges as usual.
    # These three, plus TMP_RE, hardcode the literal /tmp PREFIX as it appears
    # in `make -n` output.  That is safe today and must stay a deliberate
    # choice: the Track A ticket chore-makefile-testtmp-parameterize routes the
    # recipes through $(TESTTMP), whose default is /tmp precisely so this keeps
    # matching.  If anything ever runs make_dry_run() with TESTTMP set
    # elsewhere, all four go blind AT ONCE and fail silently — no privatization
    # (concurrent runs collide again) and no producer/consumer merge (which is
    # how test-core#555/#556 went red on 2026-07-12).  Teach them the value
    # before setting it; do not set it and hope.
    tmp_re, so_prod_re = DRY_TMP_RE, DRY_SO_PROD_RE
    loader_dir_re = DRY_LOADER_DIR_RE
    LOADER_DIR = "\0so-loader-dir"
    parent = list(range(len(groups)))
    def find(x):
        while parent[x] != x:
            parent[x] = parent[parent[x]]
            x = parent[x]
        return x
    owner = {}
    for i, g in enumerate(groups):
        text = "\n".join(g)
        toks = set(tmp_re.findall(text))
        # A PRODUCER MAY NAME THE DIRECTORY AND THE CONSUMER A FILE INSIDE IT,
        # and exact-path equality cannot see that. The C include-nesting test
        # is the whole shape in three lines: one recipe line generates 16
        # headers plus a gmain.c into `$(TESTTMP)/cnest16`, the NEXT line
        # compiles `$(TESTTMP)/cnest16/gmain.c` -- and because that next line
        # is a compile following a non-compile, the split above puts them in
        # different jobs. Their token sets are {/tmp/cnest16} and
        # {/tmp/cnest16/gmain.c, /tmp/cnest16_26}: no string in common, no
        # merge, no ordering. It passed for as long as it did only because the
        # producer's job usually got dispatched first -- a race, not a
        # dependency -- and it finally lost that race on a busy box as
        # `test-core#src:tools/expect_same.sh@276`, reporting
        # `cannot read input file: .../cnest16/gmain.c` against a job named
        # after expect_same.sh.
        #
        # So every ancestor directory strictly below TESTTMP becomes a token
        # too. STRICTLY below: TESTTMP itself would merge every job in the
        # target into one, since they all name something under it. Measured
        # before adding it -- across test-core, test-threads, lib-test,
        # test-nilpy and test-asm there are exactly THREE paths with a
        # subdirectory component, so this cannot merge anything by accident;
        # it is a named blind spot, not a widened net. Same reasoning as the
        # LOADER_DIR token below, which models a different invisible edge.
        for t in list(toks):
            d = os.path.dirname(t)
            while len(d) > len(TESTTMP):
                toks.add(d)
                d = os.path.dirname(d)
        if so_prod_re.search(text) or loader_dir_re.search(text):
            toks.add(LOADER_DIR)
        for f in toks:
            if f in owner:
                a, b = find(owner[f]), find(i)
                if a != b:
                    parent[max(a, b)] = min(a, b)
            else:
                owner[f] = i
    if any(find(i) != i for i in range(len(groups))):
        buckets = {}
        for i, g in enumerate(groups):
            buckets.setdefault(find(i), []).extend(g)
        groups = [buckets[k] for k in sorted(buckets)]
    jobs = []
    for i, g in enumerate(groups):
        jobs.append(Job(target, i, g))
    # a leading group with no compiler invocation is a prologue every other
    # job in this target depends on (setup lines: rm, mkdir, env checks)
    if len(jobs) > 1 and not any(COMPILE_RE.match(l.strip()) or
                                 SCRIPT_TEST_RE.match(l.strip())
                                 for l in jobs[0].lines):
        for j in jobs[1:]:
            j.deps.append(jobs[0])
    return jobs


def uforth_shards():
    """[(shard-label, {make overrides}), ...] — one per ANS word set, plus one
    for the uforth-native corpora.

    Why this target and not another: `test-uforth` was a SINGLE serial job of
    ~790s (learned EWMA), and it is enrolled in both `limited` and `full`. Those
    tiers carry 1064s and 1967s of total work, so on a 12-core box their
    parallel floor is 89s and 164s — meaning BOTH tiers' wall time was set by
    this one job, with eleven cores idle behind it. Sharding is the whole
    difference between a 13-minute tier and a ~4-minute one.

    The list comes from `make print-UFORTH_WORDSETS`, never a copy of it here:
    a word set added to the Makefile must not silently keep running inside
    somebody else's shard (that is exactly the invisible-coverage hole
    test-nilpy and test-uforth were both found in). If make cannot be asked,
    fall back to ONE unsharded job rather than guessing a list — a slow tier is
    a cost, a wrong list is a coverage lie.
    """
    try:
        # NOT `make -n`: under -n make would PRINT the `@echo` line instead of
        # running it, and the recipe text would parse as the word list
        # (`echo`, `'core.fr`, ...). print-% must actually execute.
        sets = subprocess.run(
            ["make", "--no-print-directory", "print-UFORTH_WORDSETS"],
            cwd=REPO, capture_output=True, text=True, timeout=60)
        names = sets.stdout.split() if sets.returncode == 0 else []
    except (OSError, subprocess.SubprocessError):
        names = []
    if not names:
        return []
    out = [("corpus", {"UFORTH_WORDSETS": ""})]
    for n in names:
        # strip the extension for the label: `blocktest.fth` -> `blocktest`,
        # so the job name reads test-uforth#blocktest.
        out.append((n.rsplit(".", 1)[0],
                    {"UFORTH_CORPUS": "", "UFORTH_WORDSETS": n}))
    return out


# Shards pulled out of the per-sha tiers and given to `slow` instead, because
# ONE of them was setting the wall time of every sweep. Measured on plexus
# 2026-08-13, full tier = 821s total:
#
#     test-uforth#blocktest   594.8s     <- 72% of the run
#     selfhost-fixedpoint      131.8s
#     test-core#1139           108.2s
#     ...2326 other jobs       in parallel behind them
#
# Sharding test-uforth already fixed the first-order problem (one 790s serial
# job); this is the residue — one shard that is slow for a REASON, not because
# it is big: bug-o-uforth-blocktest-runs-slower-under-pxx-than-under-cpython
# measures pxx-compiled uforth at 413s on blocktest.fth against CPython's 196s
# INTERPRETING the same source. So the wall was being set by a compiler
# performance bug, on every sha, in two tiers at once — and it is what made
# `limited` cost 84% of `full` (both carried this pole), which is why the
# middle rung was collapsed the same day.
#
# DEMOTED, NOT DROPPED. It runs in `slow`, which the watcher takes as an idle
# rung after the full matrix, so the corpus is still swept — just not on every
# sha. Delete this entry when the Track O ticket lands and blocktest is
# ordinary again; it is a workaround with an expiry condition, not a policy.
SLOW_SHARDS = {"test-uforth": ("blocktest",)}
SLOW_TIER = "slow"


def print_est_mem_accuracy(jobs):
    """Per-class measured peak against the estimate that scheduled it.

    The gate for feature-t-est-mem-from-measurement: the table above is derived
    from measurements, so every run has to publish the measurements that would
    revise it — otherwise it drifts back into a guess the moment the workloads
    change, which is how it got 8x wrong the first time.

    OVER is the line that matters. A job whose real peak exceeded its class
    estimate was admitted on a promise the box did not have to keep, and if
    enough of them run together the OOM killer arrives — which does not read as
    "the estimate was low", it reads as a mysterious red. Loud, and it names the
    job, because that job's number is exactly what the row should become.
    """
    seen = collections.defaultdict(list)
    over = []
    for j in jobs:
        if not (j.peak_rss and j.peak_rss > 0):
            continue
        seen[j.cls].append((j.peak_rss, j.name))
        # THE ESTIMATE THAT SCHEDULED IT IS `j.est_mem`, NOT THE CLASS ROW.
        # The row is only the cold-start value: once a job has a metric,
        # admission uses max(64MB, learned*1.4) and the row is not consulted.
        # Comparing the peak against the row therefore answers a question
        # adjacent to the one that matters, and it answers it wrongly in the
        # alarming direction -- lib-test#00 peaked at 838 MB against a 400 MB
        # row and was flagged on every single run, while the estimate it was
        # actually admitted on was 1148 MB and never came close to being
        # exceeded. A warning that fires on a healthy run is the "cries wolf"
        # failure this file's own report contract is written against.
        if j.est_mem and j.peak_rss > j.est_mem:
            cold = (j.est_mem == CLASSES.get(j.cls, {}).get("est_mem"))
            over.append((j.cls, j.peak_rss, j.est_mem, j.name, cold))
    if not seen:
        return
    mb = 1 << 20
    parts = []
    for cls in sorted(seen):
        peak, _who = sorted(seen[cls])[-1]
        est = CLASSES.get(cls, {}).get("est_mem", 0)
        parts.append("%s %d/%d" % (cls, peak // mb, est // mb))
    # The table line still quotes the class row, because revising that row is
    # what it is for -- it is a cold-start tuning aid, not a health check.
    print("  est_mem peak/est MB: %s" % "  ".join(parts))
    for cls, peak, est, who, cold in over:
        if cold:
            print("  !! est_mem TOO LOW for class %s: %s peaked at %d MB "
                  "against its %d MB COLD-START estimate (no learned metric "
                  "yet) — admitted on a promise the box did not have to keep. "
                  "Raise the row (max*1.5) in CLASSES."
                  % (cls, who, peak // mb, est // mb))
        else:
            print("  !! learned est_mem UNDERSHOT for %s (class %s): peaked at "
                  "%d MB against the %d MB its own history predicted — the 1.4 "
                  "headroom on the learned figure was not enough. The class row "
                  "is not involved; do not raise it."
                  % (who, cls, peak // mb, est // mb))


def generate(tier):
    jobs = []
    for tgt in TIERS[tier]:
        if tgt == "test-uforth":
            shards = uforth_shards()
            demoted = SLOW_SHARDS.get(tgt, ())
            for label, ov in shards:
                # `slow` is exactly the demoted shards; every other tier is
                # exactly the rest. One rule, so a shard cannot land in both
                # (double work) or neither (silent coverage hole — the thing
                # uforth_shards' docstring refuses to risk).
                if (label in demoted) != (tier == SLOW_TIER):
                    continue
                for job in split_jobs(tgt, make_dry_run(tgt, ov)):
                    job.name = "%s#%s" % (tgt, label)
                    jobs.append(job)
            if shards:
                continue
        for job in split_jobs(tgt, make_dry_run(tgt)):
            if job.cls == "conformance" and CONFORMANCE_SHARDS > 1:
                for i in range(CONFORMANCE_SHARDS):
                    lines = [ln + " --shard %d/%d" % (i, CONFORMANCE_SHARDS)
                             for ln in job.lines]
                    shard = Job(tgt, i, lines)
                    shard.name = "%s#shard%d/%d" % (tgt, i, CONFORMANCE_SHARDS)
                    jobs.append(shard)
            else:
                jobs.append(job)
    if tier == "opt":
        for i in range(OPT_SHARDS):
            j = Job("optdiff", i,
                    ["tools/optdiff.sh --shard %d/%d" % (i, OPT_SHARDS)])
            j.name = "optdiff#shard%d/%d" % (i, OPT_SHARDS)
            jobs.append(j)
    if tier in DEMOS_TIERS:
        jobs.append(demos_job())
    if tier in PASCAL_CONFORMANCE_TIERS:
        # Constructed here rather than behind a Makefile target, like optdiff
        # above: the recipe would be one line invoking a script that already
        # exists, and the Makefile is not Track T's ground (the same reason
        # task-t-enroll-libtest-demos-watcher left `demos` alone). Sharded with
        # CONFORMANCE_SHARDS so it matches the C battery's fan-out and its
        # cross-host-stable shard names.
        for i in range(CONFORMANCE_SHARDS):
            j = Job(PASCAL_CONFORMANCE_TARGET, i,
                    ["tools/run_pascal_conformance.sh ./%s %s --shard %d/%d"
                     % (COMPILER, PASCAL_CONFORMANCE_SUITE, i,
                        CONFORMANCE_SHARDS)])
            j.name = "%s#shard%d/%d" % (PASCAL_CONFORMANCE_TARGET, i,
                                        CONFORMANCE_SHARDS)
            jobs.append(j)
    if tier in FPC_CANARY_TIERS:
        jobs.append(fpc_canary_job())
    if tier in SELFHOST_GATE_TIERS:
        jobs.append(selfhost_fixedpoint_job())
    if tier in SIZE_CANARY_TIERS:
        jobs.append(size_canary_job())
    assign_selectors(jobs)
    return jobs


# The pre-run banner's headline count, kept so the END of the run can
# reconcile against it. The banner is computed BEFORE the first job starts and
# is therefore structurally unable to see a job whose corpus need is discovered
# mid-run -- so its number is a LOWER BOUND, not a total.
#
# Measured 2026-09-22, and the cost was two seats and an invented cause: the
# banner said `40 job(s)` and the report said `46 SKIP`. Two seats independently
# subtracted and concluded six skips had ANOTHER cause, one of them reasoning
# as far as a missing cross-linker. There was no second cause -- the six were
# test-c-conformance#shard0..5, the NATIVE shards, which skip in-run for the
# same absent c-testsuite the banner already named (its `24` is 4 cross arches
# x 6 shards). Both subtractions were arithmetically correct over two different
# populations, which is why neither seat doubted them.
#
# CORRECTING THE ROW WAS THE WRONG REPAIR AND WAS THE FIRST ONE PROPOSED:
# hardcoding 46 restores today's number and leaves the mechanism, so it goes
# silently wrong the next time a corpus-dependent family skips in-run. This
# reconciles by RECOMPUTING at the end, where both numbers exist, so it cannot
# go stale -- the same reason `skips` above is recomputed rather than reusing
# the pre-run `nskip`.
_CORPUS_BANNER_NJOBS = None


def corpus_reconciliation(jobs):
    """Reconcile the pre-run corpus banner against the end-of-run skips.

    Returns a line to print, or None when there is nothing to say (no banner
    was shown). Prints the arithmetic rather than asserting it, because a
    discrepancy here is information about the DETECTOR, not a reason to fail a
    run: a new in-run corpus skip is a legitimate thing to discover.
    """
    if _CORPUS_BANNER_NJOBS is None:
        return None
    end = sum(1 for j in jobs
              if j.status == "skip"
              and (j.skip_reason or "").startswith(SKIP_CORPUS_ABSENT))
    pre = _CORPUS_BANNER_NJOBS
    extra = end - pre
    if extra == 0:
        return ("corpus reconciliation: banner %d + in-run 0 = %d corpus skips "
                "(pre-run detection was complete)" % (pre, end))
    if extra > 0:
        return ("corpus reconciliation: banner %d + in-run %d = %d corpus "
                "skips — the banner is a LOWER BOUND and %d job(s) were only "
                "found to need a corpus once running; do not read the "
                "difference as a second cause" % (pre, extra, end, extra))
    return ("corpus reconciliation: banner %d but only %d corpus skip(s) at the "
            "end — the pre-run detector OVERCOUNTED, which it has never done "
            "before; treat this as a bug in the detector, not in the tree"
            % (pre, end))


def corpus_warning(absent, njobs):
    """The loud, actionable version of 'N jobs skipped'.

    `absent` maps corpus tree -> how many jobs it silences (a job may name two
    trees, so these do NOT sum to `njobs` — the headline count must be the
    distinct-job one, or it contradicts the report's skip line).  Names the
    trees and prints the exact fetch command, because the failure mode this
    guards against is a box reporting GREEN for tests it never ran.
    """
    # Recorded HERE rather than at the call sites, of which there are two: a
    # second copy of this assignment is a name standing in for the thing it
    # names, which is the failure this file's SKIP_* constants exist to avoid.
    global _CORPUS_BANNER_NJOBS
    _CORPUS_BANNER_NJOBS = njobs
    names = sorted(absent)                       # [(root, tree), ...]
    width = max(len("%s/%s" % k) for k in names)
    lines = ["",
             "  " + "!" * 68,
             "  !! CORPUS MISSING — AT LEAST %d job(s) will SKIP, not run." % njobs,
             "  !! A green verdict here does NOT cover them.",
             "  !! (pre-run detection only: a job whose corpus need is",
             "  !!  discovered mid-run skips IN ADDITION to these, so do NOT",
             "  !!  subtract this from the report's skip total -- see the",
             "  !!  corpus reconciliation line at the end of the run.)",
             "  !!"]
    for k in names:
        lines.append("  !!   %-*s  %3d job(s)" % (width, "%s/%s" % k, absent[k]))
    lines += ["  !!",
              "  !! Fetch them (gitignored, nothing enters the repo):"]
    hints = {root: hint for _, root, hint in CORPUS_ROOTS}
    # Trees WITH a known fetcher are listed one per line with their command;
    # only the remainder falls through to the root hint. Grouping them all under
    # one line is what let a fetchable tree inherit "not fetchable".
    for root in sorted({r for r, _ in names}):
        rest = []
        for _, m in sorted((r, m) for r, m in names if r == root):
            cmd = CORPUS_FETCHERS.get((root, m))
            if cmd:
                lines.append("  !!   %s/%s — fetch it: %s" % (root, m, cmd))
            else:
                rest.append(m)
        if rest:
            lines.append("  !!   " + hints[root] % " ".join(rest))
    lines += ["  " + "!" * 68, ""]
    return "\n".join(lines)


def selfhost_fixedpoint_job():
    """The self-host gate, as a JOB.

    It used to be asserted only inside `make compiler/pascal26`, which meant a
    broken gate looked like a broken box: make failed, testmgr exited rc=1, and
    the watcher logged "no report — infra problem, not recording a verdict".
    The single most important property in the project failed SILENTLY, 1445
    times in the borg log. As a job it can be RED, bisected to a culprit, and
    ticketed like anything else.

    Seeds from the committed pinned stable, so the answer is identical on every
    box; see tools/selfhost_fixedpoint.sh for the two properties it checks.
    """
    j = Job("selfhost-fixedpoint", 0, ["tools/selfhost_fixedpoint.sh"])
    j.name = "selfhost-fixedpoint#00"
    j.cls = "selfhost"
    j.sel = "selfhost-fixedpoint#src:compiler/compiler.pas"
    j.est_mem = CLASSES["selfhost"]["est_mem"]
    return j


def demos_job():
    """`make demos` — every example built against the PIN, as an ADVISORY job.

    task-t-enroll-libtest-demos-watcher wanted this enrolled and could not,
    because `demos` ends `exit 0` regardless of failures. That is not an
    oversight to fix: the recipe says so out loud -- "demos is a dashboard, not
    a gate; FAILs -> file a ticket" -- and its neighbour `c-interop-devtest`
    repeats the pattern with "keep lib-test as the green gate". Track B chose
    it, and changing the Makefile to make demos gate would overturn that
    decision from the wrong lane.

    So take the verdict from the OUTPUT instead of the exit status, and mark the
    job ADVISORY. Both halves matter:

      * reading `  FAIL  <src>` lines means testmgr sees a broken demo without
        the Makefile changing its contract for humans typing `make demos`;
      * advisory means a broken demo is a NOTICE for Track B in tstate, not a
        red that gates every other lane's push -- which is exactly the status
        the recipe already assigns it.

    The result is what the ticket actually asked for ("a commit that breaks a
    demo compile shows up in tstate") without the policy change it assumed was
    required.

    `grep -q` alone would invert the verdict, so the pipeline is written to
    preserve the output for the log and fail only on a match.
    """
    j = Job("demos", 0,
            ["out=$(make demos 2>&1); printf '%s\\n' \"$out\"; "
             "! printf '%s\\n' \"$out\" | grep -q '^  FAIL  '"])
    j.name = "demos#00"
    j.cls = "corpus"          # builds every example; not a unit-sized job
    j.advisory = True
    j.sel = "demos#src:examples"
    return j


def fpc_canary_job():
    """`make bootstrap`'s FIRST line: does FPC still accept our own source?

    The FPC seed is the cold-start path — the only way to rebuild the compiler
    on a box with no blessed pascal26, and the escape hatch when a self-hosted
    binary is lost.  Nothing day-to-day uses it, so it rots silently: master sat
    broken for an unknown time (a forward decl whose parameter got renamed, a
    routine that moved) because every normal build starts from the self-hosted
    seed.  Each break is trivial the day it lands and archaeology a year later.

    Compile-only: no fixedpoint, no bootstrap chain.  "FPC still accepts the
    source" IS the signal.  ADVISORY — a red here is a notice for Track A
    (it's compiler/** drift), not a gate on anyone's push.
    """
    out = TESTTMP + "/p26_fpc_canary"              # -> private scratch
    cmd = " ".join([FPC_BIN] + FPC_FLAGS +
                   ["-FU" + out + "_u", "-FE" + out + "_u",
                    "-o" + out, COMPILER_SRC.strip('"')])
    j = Job("fpc-bootstrap", 0,
            ["mkdir -p %s_u && %s" % (out, cmd)])
    j.name = "fpc-bootstrap#00"
    j.cls = "selfhost"
    j.advisory = True
    j.est_mem = CLASSES["selfhost"]["est_mem"]
    return j


def size_canary_job():
    """Has the empty-image floor moved? -> Job

    A DELTA gate against tools/size_baseline.json, not a ceiling: a ceiling
    needs a number a human must maintain and defend, a delta needs only the last
    measurement. It blesses none of the current sizes — 103,692 B of bss on a
    ~400 KB part is the subject of an open Track A ticket — it only makes the
    next move visible on the commit that made it.

    ADVISORY, for the same reason `demos` is: a size that grew is a decision for
    the owning lane, not grounds to fail everyone's verdict. twatch still
    reports and tickets it, so the signal arrives; it just does not hold the
    tier hostage. A ratchet that reds the fleet until someone re-baselines is a
    ratchet somebody eventually switches off, and this repo has written that
    down twice already.
    """
    j = Job("size-canary", 0, ["python3 tools/size_canary.py"])
    j.name = "size-canary#00"
    j.cls = "unit"
    j.advisory = True
    return j


# -------------------------------------------------------------- sampling ---
def meminfo():
    """The /proc/meminfo fields we schedule against, in bytes."""
    want = ("MemAvailable:", "MemTotal:", "SwapFree:", "SwapTotal:")
    out = {}
    with open("/proc/meminfo") as f:
        for ln in f:
            k = ln.split(":", 1)[0]
            if ln.startswith(want):
                out[k] = int(ln.split()[1]) << 10
    return out


def mem_available():
    return meminfo().get("MemAvailable", 0)


def mem_pressure():
    """`some avg10` from /proc/pressure/memory: percent of the last 10s in
    which at least one task stalled on memory.

    This is the signal MemAvailable cannot give us.  A box that is swapping
    hard still reports gigabytes "available" (MemAvailable counts reclaimable
    page cache and knows nothing about swap), so reclaim looks healthy right
    up to the point the desktop stops scheduling — that is how the 2026-07-12
    freeze got past admission.  PSI measures the stall itself, so it rises
    while the box is still saveable.  Returns 0.0 where PSI is unavailable
    (pre-4.20 kernel, CONFIG_PSI off), which degrades us to the old behaviour
    rather than blocking every job.
    """
    try:
        with open("/proc/pressure/memory") as f:
            for ln in f:
                if ln.startswith("some "):
                    for field in ln.split()[1:]:
                        k, _, v = field.partition("=")
                        if k == "avg10":
                            return float(v)
    except (OSError, ValueError):
        pass
    return 0.0


def cpu_times():
    with open("/proc/stat") as f:
        parts = f.readline().split()
    vals = list(map(int, parts[1:]))
    idle = vals[3] + (vals[4] if len(vals) > 4 else 0)
    return idle, sum(vals)


def job_env():
    """The environment every job runs in.

    Same rule as the stdin=DEVNULL note in launch(): a job must not get a
    different answer depending on how the run was launched -- and "is anyone
    logged in at this box" is exactly that kind of difference. It became real
    on 2026-08-20, when borg's PSU died and the headless watcher box turned
    into the human's workstation: jobs began inheriting a desktop session
    environment, and from 08-21 test/test_c_gtk_call.pas hung forever after
    printing `gtk_init resolved and called successfully!`.

    Measured on plexus at 9170a6193, same binary each time:

        default (session bus present)      hangs, killed at 240s
        NO_AT_BRIDGE=1                     0.31s, rc=0
        DBUS_SESSION_BUS_ADDRESS unset     STILL HANGS, killed at 45s

    That third line is why unsetting the bus is not the fix: with no bus
    address, GTK's at-spi bridge tries to AUTOLAUNCH one and blocks there
    instead. NO_AT_BRIDGE (GTK2/3) and GTK_A11Y=none (GTK3+) turn the bridge
    off outright, which is the only thing a test process wants from
    accessibility. Nothing under test/ exercises a11y.

    Set here rather than in the recipes: it is a property of "running as a
    test", not of any one test, and the next GUI test to be written must not
    have to know this.

    A BLOCKLIST WAS THE WRONG SHAPE, and the two lines below are what is left
    of it. NO_AT_BRIDGE/GTK_A11Y fixed a11y; the next opportunistic client of a
    display, session bus, keyring, portal or notification daemon hangs exactly
    the same way and costs another multi-day outage to find, because the repo
    will not have changed. Measured on this box: 22 desktop/session variables
    reach every job, among them DBUS_SESSION_BUS_ADDRESS, DISPLAY,
    WAYLAND_DISPLAY, XAUTHORITY, XDG_RUNTIME_DIR (which is where at-spi
    autolaunches its bus) -- and an unrelated third-party API key.

    So: allowlist. A job starts from a declared environment and inherits
    nothing else.

    THE FAILURE MODE THIS MUST NOT HAVE is the mirror image of the one it
    fixes: strip something a job needs and a green turns red for a reason
    nobody can see from the log. Three things keep that from happening.

      * **Pass-through is by DEMONSTRATED need, not by guess.** A job whose
        recipe TEXT names a session variable gets the session environment. That
        is not a signature list that goes stale -- it is a direct read of the
        thing being executed, and it is exactly right for the six Xvfb jobs and
        the handful that reference $DISPLAY. A program that opens a display
        WITHOUT its recipe saying so is the GTK case, and is precisely what
        this is for.
      * **It is reported, not silent.** The run prints what it stripped and
        which jobs kept the session, once, so a changed verdict has a visible
        cause in the same log.
      * **There is an escape hatch.** TESTMGR_INHERIT_ENV=1 restores the old
        behaviour for one run, for when you are debugging this and not with it.
    """
    # Cheap and unconditional: a pinned TMPDIR that does not exist turns every
    # mkdtemp in every job into a FileNotFoundError, and job_env() is reached by
    # devtests that import this module without ever creating RUN_TMP.
    try:
        os.makedirs(JOB_TMP, exist_ok=True)
    except OSError:
        pass            # the run is already failing for a better reason
    if os.environ.get("TESTMGR_INHERIT_ENV") == "1":
        env = dict(os.environ)
        env.update(BASE_ENV_KEEP)
        return env
    keep = dict(BASE_ENV_KEEP)
    for k, v in os.environ.items():
        if k in ENV_ALLOW or k.startswith(ENV_ALLOW_PREFIXES):
            keep[k] = v
    return keep


# Exact names every job gets. Deliberately short: this is the environment a
# build-and-run needs, not the environment a login shell has.
ENV_ALLOW = frozenset({
    # TMPDIR is NOT here: it is PINNED in BASE_ENV_KEEP below, and a name in
    # both sets resolves differently depending on which branch of job_env()
    # runs -- the allowlist loop assigns AFTER the BASE_ENV_KEEP copy, so the
    # parent would win here while the pin wins under TESTMGR_INHERIT_ENV=1.
    # No variable is in both today; keeping it that way is what stops that
    # asymmetry from ever mattering.
    "PATH", "HOME", "USER", "LOGNAME", "SHELL", "PWD",
    "LANG", "LANGUAGE", "TERM",
    "CC", "CXX", "AR", "LD", "MAKEFLAGS", "MAKELEVEL", "MFLAGS",
    "LD_LIBRARY_PATH", "PKG_CONFIG_PATH", "SOURCE_DATE_EPOCH",
})
# Families kept whole. PXX_/TESTMGR_ are ours; LC_ is locale; QEMU_ is the
# cross-target runner's.
ENV_ALLOW_PREFIXES = ("PXX_", "TESTMGR_", "LC_", "QEMU_")
# Set for every job regardless of what the parent had.
BASE_ENV_KEEP = {
    "NO_AT_BRIDGE": "1",       # GTK2/3: do not start the a11y bridge
    "GTK_A11Y": "none",        # GTK3+: same, newer spelling
    # PIN the scratch root into the make we spawn, rather than passing it
    # through. Reading TESTTMP (line ~920) taught the MATCHERS the value; it did
    # not teach the PRODUCER, and this environment is an allowlist that TESTTMP
    # was not on -- so `TESTTMP=/foo tools/testmgr.py ...` rebuilt TMP_RE, the
    # three make_dry_run expressions, _REASON_TMP_RE and RUN_TMP around /foo
    # while make, stripped of the variable, kept emitting /tmp. Every matcher
    # then hunted a prefix no recipe produced: all four blind at once, silently,
    # which is the exact failure the comment on them describes. Measured
    # 2026-08-30: job_env() returned no TESTTMP and `make -s print-TESTTMP`
    # under that environment printed /tmp.
    #
    # Setting it (not allowlisting it) is what makes the agreement structural:
    # `?=` in the Makefile means our value always wins, so the producer cannot
    # disagree with the matchers even when the Makefile's own DEFAULT moves --
    # which is what bug-a-testtmp-defaults-to-a-path-every-checkout-shares does.
    # Our default stays /tmp deliberately: reap_stale() and sweep_stale() find
    # abandoned scratch by globbing this root, and a per-checkout root would
    # scatter them where no run looks.
    "TESTTMP": TESTTMP,
    # PIN the jobs' temp root too, for the same reason and with a bigger
    # population: `TMPDIR` is read by ~20 tools/*.sh as `${TMPDIR:-/tmp}`,
    # honoured natively by every tempfile.mkdtemp() in ~150 devtest sites, and
    # preserved by the allowlist above -- and NOTHING IN THE REPO EVER SET IT.
    # A channel wired end to end with no producer, so every one of those sites
    # fell through to /tmp and left its directory there forever.
    #
    # That is what took seven dark for ten hours on 2026-09-07: ~40 families of
    # never-reaped temp dirs, 1,048,561 inodes between them, `/tmp` at 8 free of
    # 1,048,576 while bytes read 9% used. No single runaway -- which is why it
    # arrives as a cliff rather than a slope, and why chasing the families one
    # at a time was never going to converge.
    #
    # Setting it moves all of them at once into a directory that is ALREADY
    # reaped twice over. It is the same repair as TESTTMP's above, one variable
    # over, and the comment there names the shape exactly: reading the variable
    # taught the matchers, it did not teach the producer.
    "TMPDIR": JOB_TMP,
}
# The session/desktop family. A job gets these ONLY if its own recipe names one
# of them -- see job_env_for(). Kept as an explicit set so the report can say
# what it dropped by name instead of "some variables".
SESSION_ENV = (
    "DISPLAY", "WAYLAND_DISPLAY", "XAUTHORITY", "XDG_RUNTIME_DIR",
    "DBUS_SESSION_BUS_ADDRESS", "SSH_AUTH_SOCK", "GPG_AGENT_INFO",
    "GTK_MODULES", "QT_ACCESSIBILITY", "QT_IM_MODULE", "QT_IM_MODULES",
    "XMODIFIERS", "DESKTOP_SESSION", "GDMSESSION",
    "GNOME_DESKTOP_SESSION_ID", "GNOME_SETUP_DISPLAY",
    "XDG_CURRENT_DESKTOP", "XDG_SESSION_TYPE", "XDG_SESSION_DESKTOP",
    "XDG_SESSION_CLASS", "XDG_MENU_PREFIX", "XDG_DATA_DIRS",
    "XDG_CONFIG_DIRS", "IM_CONFIG_ENTRY",
)


def job_needs_session(job):
    """Does this job's own recipe text name a session variable, or Xvfb?

    A direct dependency read, not a heuristic about behaviour: if the recipe
    names $DISPLAY it needs DISPLAY. Anything that reaches a display without
    its recipe saying so is the failure this whole function exists to stop.

    Deliberately NOT triggered by `xvfb-run` / `Xvfb` / `gui_shot`, which was
    the first draft and is backwards. Those tools START A DISPLAY OF THEIR OWN
    and hand it to the child — the three GTK jobs here all run under
    `xvfb-run -a` — so they are precisely the jobs that want the session
    stripped, not passed through. Matching on the tool name would have
    re-admitted the session bus to the exact jobs whose at-spi hang started
    this. Only a literal reference to a session VARIABLE counts.
    """
    body = "\n".join(getattr(job, "lines", []) or [])
    return any(v in body for v in SESSION_ENV)


def job_env_for(job):
    """job_env(), plus the session environment for jobs that demonstrably need it."""
    env = job_env()
    if job_needs_session(job):
        for v in SESSION_ENV:
            if v in os.environ:
                env[v] = os.environ[v]
    return env


def env_strip_report(jobs):
    """One line naming what was dropped and who kept it. "" if nothing to say."""
    dropped = sorted(v for v in SESSION_ENV if v in os.environ)
    if not dropped:
        return ""
    kept = [j.sel or j.name for j in jobs if job_needs_session(j)]
    head = ("testmgr: job environment is an ALLOWLIST — dropped %d session/"
            "desktop variable(s) (%s%s)"
            % (len(dropped), ", ".join(dropped[:6]),
               ", +%d more" % (len(dropped) - 6) if len(dropped) > 6 else ""))
    if kept:
        head += ("\ntestmgr:   %d job(s) name one in their recipe and keep the "
                 "session: %s%s"
                 % (len(kept), ", ".join(kept[:3]),
                    ", +%d more" % (len(kept) - 3) if len(kept) > 3 else ""))
    else:
        head += "\ntestmgr:   no job in this tier names one; all run session-free"
    return head


# -------------------------------------------------------------- executor ---
class Manager:
    def __init__(self, jobs, args, scale, logdir):
        self.jobs = jobs
        self.args = args
        self.scale = scale
        self.logdir = logdir
        self.running = []
        self.nproc = os.cpu_count() or 1
        self.last_stall_msg = 0.0
        # co-tenancy state: when we last SAW another clone's run, and which
        # repos they came from (reported at the end, so a red read months later
        # still says the box was shared)
        self._peer_polled = -PEER_POLL_PERIOD
        self.peer_last_seen = -1.0
        self.peer_repos = set()
        self.core_budget = core_budget(getattr(args, "max_cores", 0),
                                       self.nproc)
        if args.deadline is None:
            # throttled runs get proportionally longer to do the same work
            args.deadline = scaled_deadline(None, self.nproc, self.core_budget)
            if args.deadline > DEFAULT_DEADLINE:
                print("testmgr: deadline %.0fs (default %.0fs x %.1f — this run "
                      "has %.0f of %d cores, so the same work takes longer in "
                      "wall-clock)"
                      % (args.deadline, DEFAULT_DEADLINE,
                         args.deadline / DEFAULT_DEADLINE,
                         self.core_budget, self.nproc), flush=True)
        self.metrics = self.heal_latched_metrics(load_metrics(), args.deadline)
        outgrown = []
        unschedulable = []
        unproven = []
        for j in jobs:
            cls_to = CLASSES[j.cls]["timeout"]
            m = self.metrics.get(metrics_key(j))
            if m and m.get("n", 0) >= METRICS_MIN_RUNS:
                j.exp_dur = m["dur"] * scale
                j.exp_cores = min(float(self.nproc), max(0.1, m.get("cpu", 1.0)))
                j.est_mem = max(64 << 20, int(m["mem"] * 1.4))
                # hang detection: a job far past its OWN expected duration is
                # killed long before the coarse class timeout would fire; the
                # class/4 floor absorbs environment shifts (corpus trees
                # appearing turns a 2s skip into a 100s real run)
                if j.timeout is None:
                    j.timeout = min(cls_to * scale,
                                    max(45.0, j.exp_dur * 10 + 15,
                                        cls_to * scale / 4))
                    # ...and the case that min() does not handle: a job whose
                    # MEASURED duration is itself past the class budget.  The
                    # class figure is the budget for an UNMEASURED job; keeping
                    # it as a ceiling over a measured one hands that job a
                    # budget it cannot finish inside, so it is killed at the
                    # ceiling every single time.  learn_timeout() cannot rescue
                    # it either — it raises the stored duration "so the next run
                    # gets room", and this same min() clamps the raise away.
                    #
                    # Measured 2026-08-19 on lib-test#src:test/crtl_exp2.c: EWMA
                    # 107.5s under a 90s `unit` budget, RED in every full tier
                    # since 2026-08-17 while passing standalone in 73.5s.  What
                    # makes it slow in a tier is intra-run parallelism (24 jobs
                    # on 12 cores) and only a PEER CLONE's run stretches the
                    # budget (effective_timeout), so the job passed when the box
                    # was SHARED and failed when it had the box to itself.
                    #
                    # Raising the budget is the floor, not the fix: a job past
                    # its class is misclassified or too big, so say so by name.
                    if j.exp_dur >= j.timeout:
                        j.timeout = j.exp_dur * OUTGROWN_MARGIN
                        outgrown.append((j, cls_to * scale))
            elif j.timeout is None:
                # NEVER earned trusted metrics here, but it may still have
                # DEMONSTRATED a duration -- learn_timeout() records one on
                # every timeout, and until now nothing read it back for this
                # job. See UNPROVEN_ESCALATIONS and unproven_budget().
                #
                # Only the BUDGET comes from the unproven metric.
                # exp_dur/exp_cores/est_mem drive scheduling order and
                # admission and must still come from a passing sample, so such
                # a job is scheduled exactly as it is today and only gets more
                # room to finish.
                want = unproven_budget(m, cls_to * scale)
                if want is not None:
                    j.timeout = want
                    # The GRANT is what gets counted, not the timeout that
                    # prompted it -- see learn_timeout(). Counting timeouts
                    # would spend the escalation on the run that discovered the
                    # job was slow, before anything had been offered.
                    j.escalated = True
                    unproven.append((j, cls_to * scale, m["dur"] * scale))
            if j.timeout is None:
                j.timeout = cls_to * scale
            # THE clamp. Applies to every path above -- class ceiling, hang
            # detector, outgrown raise -- because any of them can, with a
            # ratcheted metric behind it, name a number the run cannot afford.
            ceiling = args.deadline * MAX_JOB_DEADLINE_FRAC
            if j.timeout > ceiling:
                unschedulable.append((j, j.timeout))
                j.timeout = ceiling
        self.outgrown = outgrown
        for j, wanted in unschedulable:
            print("testmgr: %s wanted a %.0fs budget against a %.0fs deadline — "
                  "clamped to %.0fs. A job that cannot finish inside the run "
                  "cannot pass, and letting it try costs every other job's "
                  "verdict; it will TIMEOUT with a reason instead. Split it, "
                  "reclassify it, or fix what made it hang."
                  % (j.sel or j.name, wanted, args.deadline,
                     args.deadline * MAX_JOB_DEADLINE_FRAC), flush=True)
        for j, budget, observed in unproven:
            print("testmgr: %s has no trusted metrics on this box and was "
                  "observed to need %.0fs against a %.0fs `%s` budget — raised "
                  "to %.0fs for this run, ONCE. If it times out again the "
                  "budget reverts to the class figure permanently, and that "
                  "timeout is the job's own signal rather than a harness kill."
                  % (j.sel or j.name, observed, budget, j.cls, j.timeout),
                  flush=True)
        for j, budget in outgrown:
            print("testmgr: %s outgrew its `%s` budget — measured %.0fs against "
                  "%.0fs, so it could never pass. Budget raised to %.0fs for "
                  "this run; the job belongs in a bigger class or should be "
                  "split." % (j.sel or j.name, j.cls, j.exp_dur, budget,
                              j.timeout), flush=True)
        # launch longest-expected jobs first: the critical path (corpus,
        # conformance shards, selfhost chains) must start at t=0, not after
        # 600 unit jobs have churned through.  Report order stays generation
        # order — this only affects launch order.
        # The self-host fixedpoint launches FIRST, ahead of the longest-job
        # heuristic. It is the one red that invalidates every other track's
        # ground, and since dev tracks stopped running suites locally, T's
        # report latency IS the dev loop's latency — a late self-host red now
        # costs commits to unwind, not minutes.
        # The FPC seed canary joins the front group for the same reason, minus
        # the abort. It broke four times in three days (2026-08-01..03), always
        # a one-line missing forward, and always found hours later once the
        # author's context was gone — because pxx's frontend resolves a call to
        # a function defined later in the same include and FPC, being
        # single-pass, does not. So the property is invisible to every check a
        # dev runs, and the whole ask of
        # feature-t-fpc-seed-canary-closer-to-the-dev-loop is latency.
        #
        # It is 10.7s and appended LAST by generate(), so among ~1200 jobs its
        # verdict landed late in the run for no reason. First means it is known
        # at ~11s. It stays ADVISORY — it must never abort the run the way a
        # self-host red does; making it a gate is explicitly out of scope.
        front = (SELFHOST_GATE_TARGET, FPC_CANARY_TARGET)
        self.queue = sorted(jobs, key=lambda j: (
            0 if j.target in front else 1,
            -(j.exp_dur if j.exp_dur else CLASSES[j.cls]["timeout"])))
        # cores/mem-aware admission does the real throttling; the cap is just
        # a runaway guard, and >nproc lets io/qemu-idle jobs keep cores busy
        # (self.core_budget is set at the top of __init__ — the deadline is
        # derived from it and is needed before this point).
        #
        # The 2x oversubscription is a RATIO, not the number 24: it exists so
        # io- and qemu-idle jobs (cores < 1) can pack denser than the core
        # budget suggests. Tie it to the budget, or `--max-cores 6` would leave
        # the runaway guard at 24 and mean nothing until admission caught up.
        cap = (self.nproc * 2 if self.core_budget > self.nproc
               else max(2, int(round(self.core_budget * 2))))
        self.hard_cap = 1 if args.serial else (args.jobs or cap)
        self.selfhost_red = False
        # Set when the global deadline tears the run down. It is the difference
        # between "these sources are broken" and "we ran out of clock", and
        # nothing downstream could tell them apart before: a teardown published
        # verdict RED with an empty finding list, which reads as a persistent
        # regression to --status, to the fleet, and to the revert rule.
        self.timed_out = False
        self.prev_cpu = cpu_times()
        self.idle_frac = 1.0
        self.interrupted = False
        self.deadline = time.monotonic() + args.deadline
        self._started = time.time()
        # Forward-progress guarantee. See admit_forced() -- the admission gates
        # look at GLOBAL machine state (PSI, swap, MemAvailable), so a loaded box
        # can hold every job back forever. That is only sound while something of
        # OURS is running and will finish and free the resource. With nothing
        # running, waiting cannot help: it is a deadlock, not backpressure.
        self._last_progress = time.monotonic()
        self._degraded = False

    @staticmethod
    def heal_latched_metrics(metrics, deadline):
        """Drop learned durations that can only have come from a harness kill.

        learn_timeout() records "this job ran at least this long" so a job that
        genuinely got slower can escape a stale-fast expectation. The number it
        records, though, is OUR ceiling, not the job's duration -- and the
        outgrown path then doubles it into the next budget. So a hang ratchets:
        killed at the budget, budget raised from the kill, killed at the bigger
        budget, forever. test_c_gtk_call.pas climbed 90s -> 2902s -> 3522s that
        way while its three sibling GTK tests sat at 7-8s, and no run could
        unstick it because the job never passes and only a pass calls learn().
        The old comment claimed the class ceiling bounded this; the outgrown
        path overrides that ceiling, so it did not.
        
        A stored duration at or past the deadline is therefore a SCAR, not a
        measurement, and keeping it poisons every future run on this box. Drop
        it and let the job re-measure honestly: worst case it times out once
        more and re-learns a real number under the clamp.
        """
        ceiling = deadline * MAX_JOB_DEADLINE_FRAC
        healed = []
        for key, m in list(metrics.items()):
            if (m or {}).get("dur", 0) >= ceiling:
                healed.append((key, m["dur"]))
                del metrics[key]
        for key, dur in healed:
            print("testmgr: dropped a latched metric for %s (%.0fs, at or past "
                  "the %.0fs a job may have) — that figure is when the harness "
                  "gave up, not how long the job takes, and it would have been "
                  "doubled into the next budget" % (key, dur, ceiling),
                  flush=True)
        if healed:
            save_metrics(metrics)
        return metrics

    # -- lifecycle -----------------------------------------------------
    def launch(self, job):
        job.logpath = os.path.join(self.logdir, job.name.replace("/", "_") + ".log")
        logf = open(job.logpath, "wb")
        def presetup():
            os.setsid()
            try:
                os.nice(10)
            except OSError:
                pass
        # stdin=DEVNULL is NOT cosmetic. Without it a job inherits testmgr's own
        # stdin, which is a terminal under `make`, a pipe under a gate, and
        # whatever systemd hands the watcher — so a test that touches fd 0 gets
        # a DIFFERENT ANSWER depending on how the run was launched, and that
        # reads as a flaky test rather than as an environment difference.
        #
        # Measured 2026-08-14 on test/lib_platform_esp.pas, which calls every
        # Pal* entry point with fd 0: /dev/null, a pipe and a regular file each
        # produce different `seek`/`flush` values, and with stdin CLOSED the
        # test's own PalSocket() is handed fd 0 — so every later call operates
        # on a real socket instead of stdin and half the line changes. Three of
        # the flakes in bug-t-three-network-tests-flake were this, not networking.
        #
        # A job that genuinely wants input must redirect it in its own recipe,
        # which is also the only way it survives a `--job` repro.
        job.proc = subprocess.Popen(["sh", "-c", job.script()],
                                    stdin=subprocess.DEVNULL,
                                    stdout=logf, stderr=subprocess.STDOUT,
                                    preexec_fn=presetup, cwd=REPO,
                                    env=job_env_for(job))
        logf.close()
        job.t0 = time.monotonic()
        job.status = "running"
        job.attempts += 1
        self.running.append(job)

    def kill_group(self, job, sig=signal.SIGKILL):
        try:
            os.killpg(job.proc.pid, sig)
        except (ProcessLookupError, PermissionError):
            pass

    def poll_peers(self, now):
        """Notice another clone's testmgr, cheaply and repeatedly.

        Repeatedly because the contention that produced the false red started
        MID-RUN: the watcher was already going when a dev session launched its
        own gate. A startup-only check would have seen an idle box and drawn
        exactly the wrong conclusion.
        """
        if now - self._peer_polled < PEER_POLL_PERIOD:
            return
        self._peer_polled = now
        peers = foreign_runs()
        if not peers:
            return
        self.peer_last_seen = now
        for pid, repo, tier, _age in peers:
            if repo not in self.peer_repos:
                self.peer_repos.add(repo)
                print("testmgr: NOTE another testmgr shares this box — pid %d, "
                      "%s, tier %s. Both size their parallelism to the whole "
                      "box, so long jobs get %.0fx timeouts here and a kill is "
                      "retried, not called RED."
                      % (pid, repo, tier, PEER_TIME_FACTOR), flush=True)

    def contended(self, job):
        """Was another clone's run live at any point while THIS job ran?

        Deliberately "since the job started" rather than "right now": the peer
        may have finished in the second between killing us and our reap.
        """
        return job.t0 is not None and self.peer_last_seen >= job.t0

    def effective_timeout(self, job):
        # Stretch rather than retry where we can: a 111s job re-run three times
        # under contention costs more than giving it the room it needs once.
        #
        # INSTRUMENTATION IS A SECOND, INDEPENDENT STRETCH. A build carrying
        # PXXFLAGS is a slower program by construction and the CLASSES budgets
        # describe the default one. Measured on seven 2026-08-31, plain vs
        # -dPXX_HEAP_DEBUG at one sha, compiling the compiler's own source:
        # 14.62s -> 34.30s wall, 610,944kB -> 905,088kB peak RSS. Without this,
        # test-core#00 is killed on budget and takes its 1685 dependents down
        # as "not run", so an instrumented sweep loses most of the tier to the
        # cost of its own instrument -- and reports that as a red rather than
        # as a budget.
        #
        # 3.0 rather than the measured 2.35 because the factor has to cover the
        # worst job, not the average one: being killed costs the whole cascade,
        # being generous costs wall-clock on a diagnostic run nothing gates on.
        f = PEER_TIME_FACTOR if self.contended(job) else 1.0
        if os.environ.get("PXXFLAGS", "").strip():
            f *= INSTRUMENTED_TIME_FACTOR
        return job.timeout * f

    def _retriable_contention(self, job, why):
        """A kill/timeout while a co-tenant run was live is a statement about
        the BOX, not the artifact. Any class may retry it — the single-shot
        rule protects against nondeterminism in the code under test, and being
        killed by another tenant's load is not that."""
        if job.advisory or job.attempts >= RUN_RETRY_TRIES:
            return False
        if not self.contended(job):
            return False
        self._requeue_retry(job, "%s while another testmgr shared the box" % why)
        return True

    def _retriable(self, job):
        # Re-run a FAILED job before calling it RED, only in the
        # runtime-nondeterministic classes and only while attempts remain.
        # Advisory jobs never gate, so retrying them just burns time.
        return (not job.advisory
                and job.cls in RUN_RETRY_CLASSES
                and job.attempts < RUN_RETRY_TRIES)

    def _inner_timeout_shaped(self, job, now):
        """Did this FAILED job blow a budget we cannot see?

        The exit status is silent by construction here (see
        INNER_TIMEOUT_RATIO), so the DURATION is the only signal left. A job
        that has passed on this box before carries a learned EWMA; a failure
        that took many times that long is a statement about the BOX, which is
        exactly what _retriable_contention exists to act on.

        Deliberately only PROPOSES the shape -- the caller still routes it
        through _retriable_contention, so a peer must actually have been live.
        Without that gate a 9x-overlong failure could equally be a real
        performance regression, and retrying would mask the one finding the
        duration is good at surfacing.

        Fails closed: a job that has never passed here has no exp_dur and so no
        discriminator, and gets no retry. `not job.exp_dur` rather than `is
        None` is correct for once -- learn() floors at 0.05, so a stored 0.0
        means the metrics file is corrupt, and a corrupt baseline must not
        license retries.

        NOTE this does not change the job's STATUS. Calling it "timeout" would
        be the more honest word and is the wrong move: bisect_step refuses to
        bisect a timeout ([[bug-t-a-timeout-bisects-to-an-innocent-commit]]),
        so relabelling would silently suppress bisects that are sound today.
        Retry the job; leave the verdict spelled as it was.
        """
        if not job.exp_dur or job.exp_dur < INNER_TIMEOUT_FLOOR:
            return False
        if job.t0 is None:
            return False
        return (now - job.t0) >= job.exp_dur * INNER_TIMEOUT_RATIO

    def _retriable_signature(self, job):
        """A HARNESS-level failure that any class may retry — see
        RUN_RETRY_SIGNATURES. Returns the matched signature, or None.

        Deliberately independent of job.cls: the point is that `Text file busy`
        is an exec race in the harness, not a statement about the artifact, so
        the single-shot rule it bypasses is not the rule it would undermine.
        Advisory jobs are still skipped — they gate nothing, so a retry only
        costs time."""
        if job.advisory or job.attempts >= RUN_RETRY_TRIES or not job.logpath:
            return None
        try:
            with open(job.logpath, "rb") as f:
                try:
                    f.seek(-RUN_RETRY_SIG_TAIL, os.SEEK_END)
                except OSError:            # log shorter than the tail window
                    f.seek(0)
                tail = f.read().decode(errors="replace")
        except OSError:
            return None
        return next((s for s in RUN_RETRY_SIGNATURES if s in tail), None)

    def _requeue_retry(self, job, why):
        # A transient failure: put the job back on the queue for another launch
        # instead of finalizing it RED.  Do NOT add to `done` — it re-enters the
        # normal admission path and launch() bumps job.attempts.
        print("testmgr: %s %s on attempt %d/%d — retrying (flake guard)"
              % (job.name, why, job.attempts, RUN_RETRY_TRIES), flush=True)
        self.running.remove(job)
        job.proc = None
        job.t0 = job.t1 = None
        job.status = "queued"
        self.queue.append(job)

    # A target that guards its own precondition exits 0 when the precondition
    # is absent, so it lands as a PASS — indistinguishable from having run.
    # `test-uforth` on a box without ~/projects/uforth is the case that forced
    # this: enrolling it in a tier would otherwise have bought a green that
    # tested nothing, which is the exact failure
    # feature-t-enroll-uforth-in-the-tiers warns about ("a SKIP that nobody
    # notices is the failure mode to avoid here").
    #
    # Deliberately anchored: the marker must be `<target>: SKIP` at the start
    # of a line. The looser match is what bug-t-corpus-regex-invents-phantom-
    # tree was about — a regex that matched the PROSE of a skip message and
    # skipped things forever. A bundled job whose *individual recipe line*
    # self-skips is unaffected, because that line does not print this shape
    # with the job's own target name.
    _SKIP_RE_CACHE = {}

    def _self_skipped(self, job):
        """The recipe's own SKIP line, or "" if it did not skip.

        Returns the LINE rather than a bool so the reason survives into the
        report. Callers still read it as a truth value -- "" is falsy -- so the
        skip/pass decision is unchanged; what is new is that the answer carries
        its own justification instead of the caller having to reconstruct one.

        A recipe that says only `foo: SKIP` yields the bare marker, which is
        still better than "": it distinguishes "the job declined" from "the
        harness skipped it", and those have different owners.
        """
        if not job.logpath or not os.path.exists(job.logpath):
            return ""
        pat = self._SKIP_RE_CACHE.get(job.target)
        if pat is None:
            pat = re.compile(rb"(?m)^(%s: (?:corpus )?SKIP\b.*)$"
                             % re.escape(job.target.encode()))
            self._SKIP_RE_CACHE[job.target] = pat
        try:
            with open(job.logpath, "rb") as f:
                m = pat.search(f.read())
        except OSError:
            return ""
        if not m:
            return ""
        # Bounded: this lands in a JSON report that is committed to git, and a
        # recipe is free to print a paragraph after the marker.
        return m.group(1).decode("utf-8", "replace").strip()[:200]

    def reap(self):
        done = []
        now = time.monotonic()
        for job in list(self.running):
            rc = job.proc.poll()
            if rc is not None:
                if rc == 0:
                    job.t1 = now
                    # "skip", NOT "skipped": the two are different outcomes and
                    # the run loop treats "skipped" as a dependency failure, so
                    # using it here turned a box that merely lacks the uforth
                    # checkout RED — the exact false red the enrolment ticket
                    # forbids. "skip" is the pass-equivalent did-not-run status
                    # (corpus-absent uses it), which is what this is.
                    # ...and it says WHY, in the words the recipe used. A
                    # self-skip is the one kind whose reason only the job
                    # knows, so discarding its own SKIP line and re-deriving
                    # the cause later is guesswork the harness never has to do.
                    why = self._self_skipped(job)
                    job.status = "skip" if why else "pass"
                    job.skip_reason = why
                    if job.attempts > 1:
                        job.flaky = True   # failed earlier, recovered on retry
                    self.running.remove(job)
                    done.append(job)
                    self.learn(job)
                elif self._retriable(job):
                    self._requeue_retry(job, "failed (rc=%d)" % rc)
                elif self._retriable_signature(job):
                    # single-shot classes included: the signature, not the
                    # class, is what makes this safe to re-run
                    self._requeue_retry(
                        job, "failed (rc=%d) with a harness signature (%s)"
                             % (rc, self._retriable_signature(job)))
                elif (self._inner_timeout_shaped(job, now)
                      and self._retriable_contention(
                          job, "failed after %.0fs against a %.0fs expectation "
                               "— a budget inside the recipe, not ours"
                               % (now - job.t0, job.exp_dur))):
                    pass
                elif (rc < 0 and -rc in CONTENTION_SIGNALS
                      and self._retriable_contention(
                          job, "killed by SIG%s"
                               % signal.Signals(-rc).name.removeprefix("SIG"))):
                    # A job the OS killed never produced a verdict. This is the
                    # exact shape of the false NEW-RED: `Terminated` in the log
                    # with the compile line reading `ok:`.
                    pass
                else:
                    job.t1 = now
                    job.status = "fail"
                    self.running.remove(job)
                    done.append(job)
            elif now - job.t0 > self.effective_timeout(job):
                # THE BOX'S LOAD AT THE MOMENT OF THE KILL, because the report
                # otherwise cannot distinguish "the tree got slower" from "the
                # box was busy". Co-tenancy detection above only sees another
                # TESTMGR: a plain `make`, an agent's build, a toolchain install
                # are all invisible to it, so a timeout under that load is
                # published as a bare RED with no caveat and reads as a
                # regression. Measured on seven 2026-08-31: test-aarch64#132
                # timed out at 240.4s against a 2.0s learned duration during an
                # unrelated `make`, and passes 3/3 standalone on the same box at
                # the same core count.
                #
                # Recorded, NOT acted on. Load is evidence about the box, not
                # proof this job was the victim, and auto-retrying on it would
                # convert a visible red into an invisible flake -- the direction
                # this file keeps refusing to go. track-t.md already says a
                # harness that is part of the contention cannot MEASURE it; it
                # can still write down what the box was doing.
                try:
                    job.loadavg = os.getloadavg()[0]
                except OSError:
                    job.loadavg = None
                self.kill_group(job)
                job.proc.wait()
                if self._retriable(job):
                    self._requeue_retry(job, "timed out")
                elif self._retriable_contention(job, "timed out"):
                    pass
                else:
                    job.t1 = now
                    job.status = "timeout"
                    # A job that timed out ran AT LEAST this long. Record that
                    # as a lower bound, because otherwise a job that gets much
                    # slower can never learn its new duration: the hang
                    # detector caps the budget at exp_dur*10+15, learn() only
                    # runs on PASS, and so the stale-fast expectation kills
                    # every future run forever.
                    #
                    # Measured 2026-08-08: test-uforth learned 17.8s over 5
                    # runs, then Track N enrolled 13 ANS word sets and it
                    # became a 1416s job. Budget stayed min(1200, max(45, 192,
                    # 300)) = 300s, so it timed out, so it never learned, so it
                    # timed out — a permanent false RED with no way out but a
                    # human deleting the metric.
                    #
                    # Safe against a genuinely hung job: the class ceiling
                    # still bounds the next budget (min(cls_to * scale, ...)),
                    # so the worst case is one class-length run, not unbounded
                    # growth.
                    self.learn_timeout(job)
                    self.running.remove(job)
                    done.append(job)
        return done

    def learn_timeout(self, job):
        """Raise the stored expectation to what we OBSERVED before killing it.

        Not a pass, so nothing else about the metric is trusted — only that the
        job demonstrably needed more time than we gave it.
        """
        observed = max(0.05, (job.t1 - job.t0) / self.scale)
        # Same rule as heal_latched_metrics: at the clamp, this number is the
        # harness giving up, not the job's duration. Recording it is what
        # starts the ratchet -- so refuse at the source as well as on load.
        if observed >= self.args.deadline * MAX_JOB_DEADLINE_FRAC:
            print("testmgr: %s hit the per-job ceiling (%.0fs) — NOT recording "
                  "that as its duration. A job at the ceiling is hung or badly "
                  "misclassified; a bigger number cannot fix either."
                  % (job.sel or job.name, observed), flush=True)
            return
        key = metrics_key(job)
        m = dict(self.metrics.get(key) or {})
        # The job we ALREADY gave extra room to, which used it and still did not
        # finish. `observed` here is the budget WE chose, not a duration the job
        # revealed -- exactly the argument the ceiling refusal above makes -- so
        # recording it would be recording our own guess and doubling it next
        # time. Spend the escalation instead: the budget reverts to the class
        # figure and stays there, which is what makes one grant unable to
        # ratchet. See UNPROVEN_ESCALATIONS.
        if getattr(job, "escalated", False):
            m["esc"] = int(m.get("esc") or 0) + 1
            m.setdefault("dur", observed)
            m.setdefault("cpu", 1.0)
            m.setdefault("mem", CLASSES[job.cls]["est_mem"])
            m["n"] = int(m.get("n") or 0)
            self.metrics[key] = m
            print("testmgr: %s timed out at %.0fs — the budget it had was "
                  "already raised once and it did not finish, so no further "
                  "raise. Its budget reverts to the `%s` class figure and this "
                  "is a real timeout, not a harness kill: the job hangs, is "
                  "misclassified, or is too big for this box."
                  % (job.sel or job.name, observed, job.cls), flush=True)
            return
        if m.get("dur", 0) >= observed:
            return
        m["dur"] = observed
        m.setdefault("cpu", 1.0)
        m.setdefault("mem", CLASSES[job.cls]["est_mem"])
        m["n"] = int(m.get("n") or 0)      # not a passing sample; do not count
        self.metrics[key] = m
        print("testmgr: %s timed out at %.0fs — raising its expected duration "
              "from the stale value so the next run gets room (was killed by "
              "the hang detector, not by the class ceiling)"
              % (job.name, observed), flush=True)

    def sample(self):
        idle, total = cpu_times()
        pidle, ptotal = self.prev_cpu
        if total > ptotal:
            self.idle_frac = (idle - pidle) / (total - ptotal)
        self.prev_cpu = (idle, total)
        if self.running:      # per-job session RSS / cpu (metrics learning)
            agg = sample_sessions({j.proc.pid for j in self.running})
            for j in self.running:
                rss, cpu = agg.get(j.proc.pid, (0, 0.0))
                j.peak_rss = max(j.peak_rss, rss)
                j.cpu_sec = max(j.cpu_sec, cpu)

    def job_weight(self, job):
        return job.exp_dur or CLASS_WEIGHT[job.cls]

    def write_live(self, wall_t0):
        """Progress contract for frontends (./trackt, web): weighted % from
        learned expected durations — done/total job counts alone lie when one
        conformance shard outweighs a thousand unit compiles."""
        total_w = sum(self.job_weight(j) for j in self.jobs) or 1.0
        done_w = sum(self.job_weight(j) for j in self.jobs
                     if j.status in ("pass", "fail", "timeout", "skipped",
                                     "interrupted"))
        run_w = sum(min(time.monotonic() - j.t0, self.job_weight(j))
                    for j in self.running if j.t0)
        pct = min(99.0, 100.0 * (done_w + run_w) / total_w)
        red = [j.name for j in self.jobs if j.status in ("fail", "timeout")]
        elapsed = time.monotonic() - wall_t0
        write_json_atomic(LIVE_PATH, {
            "ts": time.time(), "tier": self.args.tier, "pct": round(pct, 1),
            "done": self.done_count(), "total": len(self.jobs),
            "elapsed": round(elapsed, 1),
            "eta": round(elapsed * (100 - pct) / pct, 1) if pct > 1 else None,
            "running": [{"name": j.name,
                         "elapsed": round(time.monotonic() - j.t0, 1),
                         "exp": round(self.job_weight(j), 1)}
                        for j in sorted(self.running, key=lambda j: j.t0)],
            "red": red,
            "red_src": {j.name: j.src for j in self.jobs
                        if j.status in ("fail", "timeout") and j.src}})

    def learn(self, job):
        """EWMA the passing run into the per-box metrics store."""
        dur = max(0.05, (job.t1 - job.t0) / self.scale)
        cores = 1.0 if (job.t1 - job.t0) < 0.75 or job.cpu_sec <= 0 \
            else min(float(self.nproc), job.cpu_sec / (job.t1 - job.t0))
        # a job whose RSS never got sampled (finished inside a tick, or the
        # /proc scan missed its children) must NOT learn a 32 MB footprint —
        # that used to let a swarm of self-compile/optdiff shards, each really
        # hundreds of MB, all pass admission at once.  Fall back to the class
        # estimate, which is honest about the pascal26 BSS.
        mem = job.peak_rss if job.peak_rss > 0 else CLASSES[job.cls]["est_mem"]
        key = metrics_key(job)
        m = self.metrics.get(key)
        if not m:
            self.metrics[key] = {"dur": round(dur, 2), "mem": mem,
                                 "cpu": round(cores, 2), "n": 1}
            return
        a = METRICS_ALPHA
        m["dur"] = round((1 - a) * m["dur"] + a * dur, 2)
        # MEM RATCHETS UP, DECAYS DOWN — it is not an EWMA like the others, and
        # the asymmetry is the point. `dur` and `cpu` feed SCHEDULING ORDER, so
        # a mean is what you want and being wrong costs a worse pack. `mem`
        # feeds ADMISSION, and being wrong in the two directions costs opposite
        # amounts: over-estimate and the box packs fewer jobs than it could;
        # under-estimate and it admits a job on memory it does not have.
        #
        # A plain EWMA cannot express that. It decays toward the mean, so a job
        # whose peak is occasional gets admitted at its AVERAGE footprint, and
        # the run that finally spikes meets a box already full. Measured
        # 2026-08-27: the three test-opt selfhost jobs each peaked at 521 MB
        # against a 500 MB class row, on a box carrying five workers.
        #
        # So: never learn a number below what we just watched the job do, but
        # still fall when it is genuinely lighter run after run. Upward is
        # immediate (safety), downward is smoothed (avoids a one-off spike
        # inflating the row forever).
        m["mem"] = max(int(mem), int((1 - a) * m["mem"] + a * mem))
        m["cpu"] = round((1 - a) * m.get("cpu", 1.0) + a * cores, 2)
        m["n"] = m.get("n", 0) + 1
        # A PASS proves the budget was adequate, so the escalation counter goes
        # back to full. It counts CONSECUTIVE unproven timeouts, not lifetime
        # ones: a job that passes, is broken by a later commit and times out
        # deserves the same one grant a new job gets, and a counter that never
        # resets would silently deny it.
        m.pop("esc", None)

    def admit_ok(self, job, now):
        if len(self.running) >= self.hard_cap:
            return False
        if job.resources and any(job.resources & r.resources for r in self.running):
            return False
        if self.running and self.idle_frac < 0.10:
            return False
        # don't oversubscribe cpu with jobs KNOWN to be compute-hungry —
        # io/qemu-idle jobs (cores < 1) pack denser and keep the box busy
        if (sum(j.exp_cores for j in self.running) + job.exp_cores
                > self.core_budget):
            return False
        # swap + PSI gates: MemAvailable stays optimistic on a swapping box
        # (it ignores swap entirely), so these are the guards that actually
        # see the refault storm coming.  Report the stall once per run rather
        # than silently idling — a stuck-looking scheduler must say why.
        mi = meminfo()
        # The swap floor must scale with the box, or it becomes a permanent
        # lockout. A flat 1000 MB is a QUARTER of a 4 GB swap and a rounding
        # error on a 32 GB one. Observed on borg: 8 GB MemAvailable, memory PSI
        # flat 0.00 (i.e. not thrashing at all), yet every job was held back
        # because free swap was 965 MB against the 1000 MB floor -- a 35 MB miss.
        # And it never recovers: the used swap is stale anon pages from
        # long-lived desktop processes that will never be handed back. So the
        # gate stayed shut forever and every run crawled in degraded serial mode.
        # min() keeps this NO LESS conservative than before on big-swap boxes.
        floor = min(SWAP_FLOOR, int(mi.get("SwapTotal", 0) * SWAP_FLOOR_FRAC))
        psi = mem_pressure()
        # Scaling the floor was not enough: free swap is not a pressure signal
        # at all on a desktop box, where swap fills with stale anon pages from
        # long-lived processes (browser tabs) that are never handed back. The
        # floor then latches shut permanently and admit_forced drips the run
        # through one job at a time in degraded serial mode -- 1011 jobs
        # serially, which reads as "the watcher isn't running anything".
        # Observed on borg 2026-07-20: 233 MB free swap under a 409 MB floor
        # while MemAvailable was 8.6 GB and memory PSI was flat 0.00 across
        # avg10/60/300. Low free swap only matters if the box is ACTUALLY
        # struggling, and PSI and MemAvailable measure that directly -- so
        # require one of them to corroborate before holding admission.
        # The PSI_ADMIT / MEM_FLOOR / PSI_KILL guards below are unchanged, so
        # a box that genuinely starts thrashing is still caught.
        swap_low = (mi.get("SwapTotal", 0)
                    and mi.get("SwapFree", 0) < floor)
        if swap_low and (psi > PSI_QUIET
                         or mi.get("MemAvailable", 0) < SWAP_GATE_AVAIL):
            self.note_stall("swap critically low (%d MB free, floor %d MB) "
                            "with PSI %.1f%% / MemAvailable %d MB"
                            % (mi["SwapFree"] >> 20, floor >> 20, psi,
                               mi.get("MemAvailable", 0) >> 20))
            return False
        if psi > PSI_ADMIT:
            self.note_stall("memory pressure (PSI some avg10 %.1f%%)" % psi)
            return False
        # charge est_mem for jobs too young for their RSS to show up yet
        uncharged = sum(j.est_mem
                        for j in self.running if now - j.t0 < 5.0)
        avail = mi.get("MemAvailable", 0) - uncharged
        return avail - job.est_mem > MEM_FLOOR

    def note_stall(self, why):
        """Print a memory-stall reason at most once every 30s."""
        now = time.time()
        if now - self.last_stall_msg < 30.0:
            return
        self.last_stall_msg = now
        print("testmgr: admission held — %s" % why, flush=True)

    def admit_forced(self, now):
        """THE self-heal: never sit idle with work queued.

        The admission gates in admit_ok() are all GLOBAL machine state -- memory
        PSI, swap floor, MemAvailable. None of them is about us. So a box loaded
        by somebody else (another agent's run, the twatch daemon, a browser)
        holds back every job we have, and we sleep in the scheduler loop making
        no progress until the global deadline fires, tens of minutes later. That
        is what a "hung" testmgr actually is: not stuck, STARVED.

        Backpressure is only sound while something of ours is RUNNING -- that job
        will finish and release memory, so waiting is productive. With
        self.running empty there is nothing to wait for and no reason to think
        the next tick differs from this one. Deadlock, not backpressure.

        So: nothing running + work queued + no progress for STARVE_GRACE seconds
        => force ONE job through the gates, loudly. One at a time, so we degrade
        to serial execution on a hostile box rather than piling on. Progress is
        slow instead of absent, and the run always terminates.
        """
        if self.running or not self.queue:
            self._degraded = False      # normal admission works again
            return None
        # Once starvation is established, DON'T re-serve the full grace period
        # before every subsequent job: the box is hostile, we already know, and
        # re-proving it costs STARVE_GRACE seconds per job (90s x 11 jobs = 16
        # minutes of sitting still, which is most of the "hang" all over again).
        # Stay in degraded mode -- force jobs back-to-back, one at a time -- until
        # a job passes the real gates on its own.
        grace = TICK if self._degraded else STARVE_GRACE
        if now - self._last_progress < grace:
            return None
        announced = self._degraded      # read BEFORE we set it, or the banner never prints
        self._degraded = True
        # Cheapest job first: the likeliest to fit, and the one that gets the
        # progress clock ticking again with the least added pressure.
        job = min(self.queue, key=lambda j: j.est_mem)
        if not announced:
            # WHY the gates are shut is a MEASUREMENT, not an assumption. This
            # line used to assert "OTHER load on this box" unconditionally --
            # false whenever the cheapest queued job simply does not fit here,
            # which is the common case (one 6.8 GB job on a 16 GB box). That
            # wrong assertion cost a 2026-07-20 investigation most of a day:
            # it says "not our fault", so the job's own footprint never gets
            # suspected. Name the binding constraint instead of guessing it.
            mi = meminfo()
            avail = mi.get("MemAvailable", 0)
            if avail - job.est_mem <= MEM_FLOOR:
                why = ("the cheapest queued job (%s) is estimated at %d MB and "
                       "only %d MB is available (floor %d MB) — it does not fit "
                       "alongside anything on this box"
                       % (job.name, job.est_mem >> 20, avail >> 20,
                          MEM_FLOOR >> 20))
            else:
                why = ("the memory gates are held by OTHER load on this box "
                       "(%d MB available, PSI %.1f%%, %d MB free swap)"
                       % (avail >> 20, mem_pressure(),
                          mi.get("SwapFree", 0) >> 20))
            print("testmgr: STARVED %.0fs — %d jobs queued, none running, and %s. "
                  "Forcing jobs through one at a time (degraded/serial) rather "
                  "than stalling to the deadline."
                  % (now - self._last_progress, len(self.queue), why), flush=True)
        print("testmgr: forcing %s (degraded)" % job.name, flush=True)
        return job

    def deps_ready(self, job):
        for d in job.deps:
            if d.status == "queued" or d.status == "running":
                return None
            if d.status != "pass":
                return False
        return True

    def watchdog(self):
        # two independent trips: the old MemAvailable floor (a box running out
        # of RAM outright) and memory PSI (a box that is *thrashing* — plenty
        # of MemAvailable on paper, but every task is stalling on refaults).
        # The 2026-07-12 freeze only ever showed the second one.
        psi = mem_pressure()
        if mem_available() >= (MEM_FLOOR >> 1) and psi < PSI_KILL:
            return
        if len(self.running) <= 1:
            return          # single job: let its own timeout decide
        newest = max(self.running, key=lambda j: j.t0)
        self.kill_group(newest)
        newest.proc.wait()
        self.running.remove(newest)
        if newest.requeued:
            newest.status = "fail"
        else:
            newest.requeued = True
            newest.status = "queued"
            self.queue.append(newest)
            print("testmgr: memory pressure (%s) — killed %s, requeued"
                  % ("PSI some avg10 %.1f%%" % psi if psi >= PSI_KILL
                     else "MemAvailable %d MB" % (mem_available() >> 20),
                     newest.name), flush=True)

    def teardown(self):
        """Kill everything in flight. A job killed here produced NO VERDICT.

        It used to be marked "fail", which was harmless while the only consumer
        was this process's own exit code -- a torn-down run exits 130 or 1 and
        records nothing either way. Two later consumers made that status
        load-bearing and turned it into a phantom red:

          * the REPORT, which survives the run. teardown() also fires on a
            self-host red and on --fail-fast, and those reports ARE published:
            every job that merely happened to be running alongside the real
            failure was published as a failure of its own, and twatch's merge
            (anything not PASSLIKE is red) filed the fan-out as NEW-REDs.
          * the RESUME partial, which is the same report persisted. A carried
            "fail" is authoritative by design (carried_red: a carried red is
            still a red), so a killed job would have gated the NEXT slice --
            observed on 2026-08-20 in a partial holding selfhost-fixedpoint#00
            as a 26.7s "fail" after an 8-second run, the one red in this system
            that triggers a revert.

        "interrupted" is excluded from the report's job list (like "skipped"),
        from live_progress's decided count, and from load_resume's decided
        filter -- so the next slice simply re-runs the job, which is the only
        honest answer for work that was stopped rather than judged.
        """
        for job in self.running:
            self.kill_group(job)
        for job in self.running:
            try:
                job.proc.wait(timeout=5)
            except subprocess.TimeoutExpired:
                self.kill_group(job)
        for job in self.running:
            job.status = "interrupted"
            job.t1 = time.monotonic()
        self.running = []

    # -- main loop -----------------------------------------------------
    def run(self):
        signal.signal(signal.SIGINT, self._sigint)
        signal.signal(signal.SIGTERM, self._sigint)
        failed = False
        self._wall_t0 = time.monotonic()
        self._last_live = 0.0
        while self.queue or self.running:
            if self.interrupted:
                print("\ntestmgr: SIGINT — tearing down all jobs", flush=True)
                self.teardown()
                for j in self.queue:
                    j.status = "skipped"
                self.queue = []
                return 130
            if time.monotonic() > self.deadline:
                undecided = len(self.queue) + len(self.running)
                print("testmgr: GLOBAL DEADLINE (%.0fs) exceeded — tearing "
                      "down with %d job(s) undecided. This run has NO verdict: "
                      "what it measured stands, what it never reached is "
                      "unknown, and neither is a failure of the sources."
                      % (self.args.deadline, undecided), flush=True)
                self.timed_out = True
                self.teardown()
                for j in self.queue:
                    j.status = "skipped"
                self.queue = []
                return TIMEOUT_RC
            for job in self.reap():
                self._last_progress = time.monotonic()   # a finished job IS progress
                dur = job.t1 - job.t0
                # SKIP is its own mark, never "ok": a target that guarded its
                # own precondition and exited 0 tested nothing, and the whole
                # point of detecting it is that it must not read as a pass.
                mark = {"pass": "ok", "fail": "FAIL", "timeout": "TIMEOUT",
                        "skip": "SKIP"}.get(job.status, job.status.upper())
                if job.advisory and job.status != "pass":
                    mark = "NOTICE"
                elif job.flaky:
                    mark = "flaky"          # passed, but only after a retry
                print("  [%4d/%d] %-7s %-28s %6.1fs%s" %
                      (self.done_count(), len(self.jobs), mark, job.name, dur,
                       "  (flaked, recovered on attempt %d)" % job.attempts
                       if job.flaky else ""),
                      flush=True)
                # "skip" is pass-equivalent for the GATE: the target guarded
                # its own precondition and exited 0, so there is no evidence of
                # breakage — only of absence. Counting it as a failure is how
                # enrolling test-uforth would have turned every box lacking
                # ~/projects/uforth red, which the enrolment ticket explicitly
                # forbids. It stays visible as SKIP in the report and the
                # job list; visibility is the goal, not a red.
                if job.status not in ("pass", "skip") and not job.advisory:
                    failed = True
                    # A broken self-host fixedpoint makes every other verdict at
                    # this sha suspect — the binary under test cannot reproduce
                    # itself. Tear down and let the caller publish NOW rather
                    # than after the remaining tier. Aborting is what makes the
                    # existing end-of-run publish immediate; no second publish
                    # path, so twatch's hard-won rebase/conflict handling is not
                    # exercised more often than it already is.
                    if job.target == SELFHOST_GATE_TARGET:
                        self.selfhost_red = True
                        print("testmgr: SELF-HOST RED (%s) — tearing down the "
                              "rest of the tier; every other verdict at this "
                              "sha is suspect" % job.name, flush=True)
                        self.teardown()
                        for j in self.queue:
                            j.status = "skipped"
                        self.queue = []
                        return 1
                    if self.args.fail_fast:
                        print("testmgr: fail-fast — tearing down", flush=True)
                        self.teardown()
                        for j in self.queue:
                            j.status = "skipped"
                        self.queue = []
                        return 1
            self.sample()
            self.watchdog()
            now = time.monotonic()
            self.poll_peers(now)
            if now - self._last_live >= 1.0:
                self._last_live = now
                self.write_live(self._wall_t0)
            launched = 0
            for job in list(self.queue):
                if launched >= self.hard_cap:   # sampler reacts next tick
                    break
                ready = self.deps_ready(job)
                if ready is False:
                    job.status = "skipped"
                    self.queue.remove(job)
                    failed = True
                    continue
                if ready is None:
                    continue
                if not self.admit_ok(job, now):
                    continue
                self.queue.remove(job)
                self.launch(job)
                launched += 1
                self._last_progress = now
            # Nothing admitted and nothing running? Then waiting is pointless --
            # force one job through rather than stalling to the deadline.
            if not launched:
                forced = self.admit_forced(now)
                if forced is not None:
                    self.queue.remove(forced)
                    self.launch(forced)
                    self._last_progress = now
            time.sleep(TICK)
        return 1 if failed else 0

    def done_count(self):
        # "no longer running", not "decided" -- that is live_progress's
        # question and it deliberately answers it differently.
        return sum(1 for j in self.jobs if j.status in
                   ("pass", "fail", "timeout", "skipped", "interrupted"))

    def _sigint(self, *_):
        self.interrupted = True


# ------------------------------------------------------------ calibration --
# THE SECOND PROBE, and why one was not enough.
#
# The hello.pas compile above cannot tell this fleet's boxes apart. Measured
# 2026-08-30 on plexus (Xeon E5-2620 v2, 2013): 0.25 / 0.27 / 0.26s against a
# 0.35 reference, so max(1.0, 0.74) = 1.0 — the FLOOR, not a measurement. And
# `seven` (dual Xeon E5645, Westmere, 2010, no AVX) publishes `scale: 1.0` in
# its own reports too. The two boxes therefore received byte-identical budgets,
# and the mechanism that exists so weak hardware never gets false timeouts was
# inert on every host it ran on.
#
# It is a resolution problem, not a floor problem. The floor is right (never
# shrink a budget below the reference box). A 0.26s single-threaded compile is
# dominated by process startup and page cache and has perhaps 1.3x of range
# across a decade of hardware — while the budgets it scales govern qemu-user
# EMULATION, where a Westmere and an Ivy Bridge are much further apart, and
# where the false timeouts actually landed (`test-aarch64#test_parallel_reduction`,
# 240.4s against a 240s budget, on a job that had never once passed there).
#
# So: a fixed compute loop, cross-compiled and run under qemu, timed. It is
# generated rather than kept in test/ because a probe is not a test — nothing
# should sweep it, enrol it, or wire it into a tier.
#
# bug-t-a-job-that-never-passed-on-this-box-can-never-earn-a-bigger-budget
# Filled by calibrate(); published in the report so a remote box's scale can be
# read as a measurement rather than a default.
PROBE_RATIOS = {"native": None, "emulated": None}

PROBE_EMU_ARCH = "aarch64"      # the emulator every cross-capable box has
PROBE_EMU_ITERS = 8000000       # ~0.36s emulated on the reference box
PROBE_EMU_REF = 0.36            # seconds: that loop under qemu-aarch64, plexus

PROBE_EMU_SRC = """program probe_loop;
var i, s: LongInt;
begin
  s := 0;
  for i := 1 to %d do
    s := (s + i * 3) and $FFFFFF;
  writeln(s);
end.
""" % PROBE_EMU_ITERS


def calibrate_emulated():
    """Time a fixed compute loop under qemu-user. -> ratio, or None.

    None means "NO OPINION", never "fast". Every failure path returns it — no
    emulator, a cross-compile that does not build, a run that exits nonzero —
    because the alternative is a probe that reports a small number when it
    measured nothing, and a small number here SHRINKS nobody's budget but does
    silently withhold the only evidence that would have raised one. A box with
    no qemu at all skips every job this would have covered anyway.
    """
    exe = dict(HOST_TOOLS).get(PROBE_EMU_ARCH)
    if not exe or shutil.which(exe) is None:
        return None
    src = os.path.join(RUN_TMP, "testmgr_probe_emu.pas")
    binp = os.path.join(RUN_TMP, "testmgr_probe_emu")
    try:
        with open(src, "w") as fh:
            fh.write(PROBE_EMU_SRC)
        r = subprocess.run([os.path.join(REPO, COMPILER),
                            "--target=" + PROBE_EMU_ARCH, src, binp],
                           cwd=REPO, capture_output=True)
        if r.returncode != 0:
            return None
        t0 = time.monotonic()
        r = subprocess.run([os.path.join(REPO, "tools/run_target.sh"),
                            PROBE_EMU_ARCH, binp], cwd=REPO,
                           capture_output=True)
        dt = time.monotonic() - t0
        if r.returncode != 0:
            return None
    except OSError:
        return None
    return dt / PROBE_EMU_REF


def calibrate():
    """Time known-cost work; scale all timeouts from it so weak hardware never
    gets false timeouts. -> float >= 1.0

    Two probes, combined with max(): a box slow on EITHER axis gets the bigger
    budget. The asymmetry is deliberate and it is the same one host_cpu_flags()
    argues for. A budget is a CEILING, so being generous costs hang-detection
    latency — one class-length run before the kill — while being stingy costs a
    false RED, which is indistinguishable from a regression and is the failure
    this function exists to prevent.

    WHAT THIS STILL DOES NOT FIX, stated because the scale is a single global
    number: a box slow only under emulation now gets generous NATIVE budgets
    too. That is the ceiling above, so it is cheap. The converse — a box slow
    only natively — is still served by a probe with ~1.3x of range, and no
    second probe here helps it. Per-class scales would, and are not this change.
    """
    t0 = time.monotonic()
    r = subprocess.run([os.path.join(REPO, COMPILER), "test/hello.pas",
                        os.path.join(RUN_TMP, "testmgr_probe26")], cwd=REPO,
                       capture_output=True)
    dt = time.monotonic() - t0
    if r.returncode != 0:
        sys.exit("testmgr: probe compile failed — is %s healthy?" % COMPILER)
    native = dt / PROBE_REF
    emulated = calibrate_emulated()
    scale = max(1.0, native, emulated or 0.0)
    # Kept for the REPORT, not only for stdout. A scale of 1.00 has two very
    # different causes -- "this box is at the reference speed" and "the probe
    # measured nothing" -- and only the components tell them apart. The box
    # where that distinction is load-bearing is a remote watcher whose stdout
    # nobody reads (bug-t-a-job-that-never-passed-on-this-box-can-never-earn-a-
    # bigger-budget), so the numbers have to travel with the verdict.
    PROBE_RATIOS["native"] = round(native, 2)
    PROBE_RATIOS["emulated"] = None if emulated is None else round(emulated, 2)
    # ALWAYS printed, including the x1.00 case. "The floor is the answer" is
    # what went unnoticed for the life of this function, and a line that appears
    # only when the probe found something cannot say that it found nothing.
    print("testmgr: budgets x%.2f (native probe %.2f, emulated probe %s)%s"
          % (scale, native,
             "%.2f" % emulated if emulated is not None else "no opinion",
             "" if scale > 1.0 else " — at the floor, so neither probe raised it"),
          flush=True)
    return scale


PINNED_REL = "stable_linux_amd64/default/pinned"


def unseed_pinned():
    """Never let the matrix run against a binary that IS the pinned seed.

    The documented fresh-box step is `make seed-from-stable`, which COPIES
    `pinned` onto `compiler/pascal26`. The copy gets a fresh mtime, newer than
    `compiler/compiler.pas`, so the `make compiler/pascal26` below is told
    "up to date" and no self-host build ever happens: the whole sweep tests the
    PINNED binary rather than a compiler built from the checked-out sources.
    Measured on xeon at 110774a14648 — byte-identical to `pinned`, mtime 13
    minutes newer than the sources, 17 jobs red.

    The window is not just the first run. It persists for every sha whose diff
    does not touch a compiler source — a tstate commit, a docs commit, a
    `lib/**` commit — because nothing bumps a source mtime past the binary. That
    is a concrete mechanism for the phantom-NEW-RED family: jobs go red against
    a stale compiler, then "fix themselves" at the next sha that happens to
    touch `compiler/**`, with no commit in the range able to explain either
    transition. Only selfhost-fixedpoint can see it, and when it does it reads
    as a scary self-host regression rather than "your seed is stale".

    twatch backdates the seed after a fresh clone, but only under
    `if not os.path.exists(comp)` — so every clone after its first cycle, and
    every manual run, is exposed. The invariant belongs where the matrix runs.
    Deliberately NOT fixed by editing the `seed-from-stable` rule: the Makefile
    is Track A's ground. task-t-seed-from-stable-defeats-rebuild.
    """
    comp = os.path.join(REPO, COMPILER)
    pinned = os.path.join(REPO, PINNED_REL)
    if not (os.path.exists(comp) and os.path.exists(pinned)):
        return False
    if file_sha256(comp) != file_sha256(pinned):
        return False
    # Backdate the binary rather than touching a source: touching
    # compiler.pas would make it newer than everything else and can cascade
    # into other mtime-driven rules; an epoch-old binary simply loses to every
    # source, which is exactly the ordering make should have seen.
    os.utime(comp, (0, 0))
    print("testmgr: %s is byte-identical to %s — that is the seed, not a "
          "build. Backdated it so `make` rebuilds from source; otherwise this "
          "run would have tested the PINNED binary." % (COMPILER, PINNED_REL),
          flush=True)
    return True


def build_compiler():
    """Build the compiler into paths PRIVATE to this clone.

    The Makefile's BUILD_COMPILER/VERIFY_COMPILER default to the fixed global
    paths /tmp/pascal26-build and /tmp/pascal26-verify -- shared by every clone
    on the box. Two testmgr runs in DIFFERENT checkouts (a dev gate in one, the
    twatch daemon's in another) therefore write the same two files, and the
    self-host fixedpoint step then `cmp`s one clone's binary against the
    OTHER's. It reports "differ: byte 97" and the run dies with a self-host
    failure that never happened -- a fabricated regression on the very gate that
    blesses the stable binary. Reproduced here on 2026-07-13 while testing the
    run lock; it is the non-job half of chore-makefile-testtmp-parameterize
    (testmgr already rewrites /tmp/ for JOB scripts, but `make` runs outside
    that rewrite).

    The run lock cannot fix this: the collision is between REPOS, not within one.
    These are plain `:=` make variables, so overriding them on the command line
    needs no Makefile change (that sweep stays Track A's ticket).
    """
    unseed_pinned()
    priv = "/tmp/pascal26-build-%s" % REPO_TAG
    # PXXFLAGS ON THE COMMAND LINE, NOT INHERITED. The Makefile declares
    # `PXXFLAGS :=`, and a make variable assigned in the makefile BEATS the
    # environment -- so exporting it does nothing and does so silently, which is
    # the worst available failure for an instrumentation switch.
    #
    # This is what lets a diagnostic sweep run THROUGH testmgr instead of
    # through bare `make`: an instrumented `make test-core` on seven dies at
    # test_hw_random_intrinsics with SIGILL (no RDRAND on a 2010 Westmere) after
    # 915 of 1735 compiles, because bare make has no idea a job can be
    # impossible on a host. testmgr does (HOST_CAPS; that job no longer needs
    # it, since the draw now asks the CPUID probe), so routing the sweep here
    # is the difference between 52.7% coverage and all of it. Empty/unset
    # changes nothing.
    build_argv = ["make", "--no-print-directory", COMPILER,
                  "BUILD_COMPILER=%s-build" % priv,
                  "VERIFY_COMPILER=%s-verify" % priv,
                  "BUILD_COMPILER_MANAGED=%s-mbuild" % priv,
                  "VERIFY_COMPILER_MANAGED=%s-mverify" % priv]
    pxxflags = os.environ.get("PXXFLAGS", "").strip()
    if pxxflags:
        build_argv.append("PXXFLAGS=%s" % pxxflags)
        print("testmgr: building the compiler with PXXFLAGS=%s — this run's "
              "verdicts describe an INSTRUMENTED binary, not the default one"
              % pxxflags, flush=True)
    r = subprocess.run(build_argv, cwd=REPO)
    if r.returncode == 0:
        return True
    # The make rule demands a ONE-PASS fixedpoint: seed compiles the sources to
    # stage2, stage2 compiles them to stage3, cmp stage2 stage3. That holds only
    # if the seed ALREADY matches the current sources. It does not after any
    # codegen-changing commit -- stage2 was produced by the old seed, stage3 by
    # the new stage2, so they legitimately differ and convergence needs one more
    # round. Bootstraps have always worked this way.
    #
    # A watcher hops across SHAs with a persistent compiler/pascal26, so its seed
    # is stale constantly: `differ: byte 97` appeared 1445 times in the borg log,
    # each one killing testmgr before it ran a single test ("no report (rc=1) --
    # infra problem, not recording a verdict"). That is why the watcher kept
    # falling behind: it was not testing, it was failing to build.
    #
    # So iterate to a REAL fixedpoint -- but bounded, and still fail loudly if it
    # never converges: a compiler that cannot reproduce itself is a genuine bug,
    # and quietly looping until it does would hide exactly the thing the
    # self-host gate exists to catch.
    if not converge_seed(priv):
        print("testmgr: building %s failed" % COMPILER, flush=True)
        return False
    return True


def report_build_failure(args):
    """Report an unbuildable compiler as INFRA — a run that did not happen.

    This used to emit a RED verdict carrying a synthetic failing
    `selfhost-fixedpoint#00` job, so that a build failure would "act like a
    normal red": bisected to a commit and filed as a regression. That was
    backwards, and on 2026-08-07 it cost plexus a day of false reds. A build
    failure is a statement about THIS BOX (a stale or poisoned seed binary,
    a missing toolchain, a full disk), not about the sources — and the box is
    exactly the thing a per-sha verdict is not allowed to be about. The
    synthetic job then made it worse: it diffed to NEW-RED, opened a ledger
    entry, and the bisector narrowed it to an innocent commit
    (4ce9b3fc0974), which a lane could legitimately have reverted.

    So: emit a report — the watcher NEEDS to see this, and dying rc=1 with no
    report is what made the failure look like a mystery — but emit it as
    `INFRA` with NO jobs. No jobs means nothing can be diffed, so no NEW-RED,
    no ledger entry, and no bisect can be manufactured out of it. twatch
    treats INFRA as "reseed from the pinned stable and retry once", and
    reports the host DEGRADED if that does not fix it. The sha stays untested
    and honestly says so, which is the whole point: a broken box must not be
    able to say "master is broken".
    """
    return write_infra_report(
        args, "compiler build failed (see log); no test was run",
        headline="the compiler cannot be built from these sources on this box")


def write_infra_report(args, reason, headline=None, rc=1):
    """Emit `verdict: INFRA` with NO jobs, for any run that did not happen.

    Split out of report_build_failure() so a second INFRA condition cannot grow
    a second emitter that drifts from this one -- an unbuildable compiler and a
    scratch filesystem with no room left are the same claim about the box, and
    the docstring above already named "a full disk" as an example while nothing
    could actually detect one.

    No jobs is the load-bearing part, and it is why this is worth sharing rather
    than reproducing: nothing can be diffed, so no NEW-RED, no ledger entry and
    no bisect can be manufactured out of a box that could not run.
    """
    print("\n== testmgr report (tier %s) ==\n  INFRA    %s — no verdict\n"
          % (args.tier, headline or reason))
    if args.report_json:
        rep = {"tier": args.tier, "wall": 0.0, "scale": 1.0,
               "verdict": "INFRA", "reason": reason,
               "slow": [], "jobs": []}
        # The headroom reading rides on the INFRA report too, and this is the
        # case it exists for: an infra row has no jobs to assemble a report
        # from, which is exactly why a patch that adds a field to the report
        # assembly skips it -- and exactly the row where the number decides the
        # diagnosis. See the ticket's own warning about this.
        rep.update(HEADROOM.get("at_start") or fsheadroom.row(TESTTMP))
        with open(args.report_json, "w") as f:
            json.dump(rep, f, indent=1)
    return rc


def converge_seed(priv, max_rounds=4):
    """Iterate seed -> stage_n until stage_n reproduces itself, then install it.

    Returns True if a fixedpoint was reached (and compiler/pascal26 now holds it).
    """
    src = os.path.join(REPO, "compiler", "compiler.pas")
    seed = os.path.join(REPO, COMPILER)
    if not os.path.exists(seed):
        return False
    print("testmgr: seed is stale for these sources (one-pass fixedpoint failed) "
          "— iterating the bootstrap to convergence", flush=True)
    cur = seed
    for rnd in range(1, max_rounds + 1):
        a = "%s-iter%d-a" % (priv, rnd)
        b = "%s-iter%d-b" % (priv, rnd)
        for stage, out in ((cur, a), (a, b)):
            r = subprocess.run([stage, src, out], cwd=REPO,
                               stdout=subprocess.DEVNULL, stderr=subprocess.STDOUT)
            if r.returncode != 0 or not os.path.exists(out):
                print("testmgr: bootstrap round %d failed to compile" % rnd,
                      flush=True)
                return False
        if filecmp.cmp(a, b, shallow=False):
            # a reproduces itself byte-for-byte: that IS the fixedpoint.
            shutil.copyfile(a, seed)
            os.chmod(seed, 0o755)
            print("testmgr: bootstrap converged after %d round(s) — seed refreshed"
                  % rnd, flush=True)
            return True
        cur = a         # not yet: use this stage as the next seed
    print("testmgr: bootstrap did NOT converge in %d rounds — this is a real "
          "self-host bug, not a stale seed" % max_rounds, flush=True)
    return False


# ------------------------------------------------------------- benchmark ---
# --bench face (feature-testmgr-opt-tier-and-benchmarks): fixed workload
# suite spanning the regimes the -O3 campaign identified, each at every
# BENCH_LEVEL. Output equality across levels is verified FIRST (canary: a
# timing row from a miscompiled binary is worse than none), then wall time =
# min of BENCH_RUNS runs. Rows append to tstate/bench.tsv (greppable
# history); a same-host (workload, level) slower than the previous recorded
# row by >BENCH_SLOW_PCT is flagged. Serial on purpose — timing needs a
# quiet box, so this never goes through the parallel Manager.
BENCH_LEVELS = ("-O0", "-O2", "-O3")
BENCH_RUNS = 5                 # target CLEAN runs; the number is min over them
BENCH_SELF_RUNS = 3            # self-compile is ~10s a run: 3 is plenty
BENCH_EXTRA_TRIES = 5          # spare attempts to replace runs lost to contention
BENCH_SLOW_PCT = 10.0
# Contention guard. A single-threaded CPU benchmark spends ~all its wall time ON
# a cpu, so child cpu-time (user+sys, from rusage) ~= wall. When wall runs ahead
# of cpu the process was descheduled -- another load spiked during the run -- and
# that timing is contaminated: discard it and take another run (this is the
# before/during/after cpu check, done per run from the child's own accounting
# rather than by sampling the box). Kept runs' MIN is the reported number, so a
# spike can only ever be thrown away, never averaged in. Tunable for noisy hosts.
BENCH_CPU_WALL_MAX = float(os.environ.get("TESTMGR_BENCH_CPU_WALL_MAX", "1.06"))
BENCH_CPU_MIN_S = 0.03        # below this, wall/cpu is startup jitter -- don't judge
BENCH_QUIET_LOAD_FRAC = 0.60  # per-core load1 above this: box busy, wait to start
BENCH_QUIET_WAIT_S = 10.0     # cap on that pre-run wait (no-op on a quiet host)
BENCH_TSV_REL = "devdocs/progress/tstate/bench.tsv"
# The clock a row was taken at, as a FACT rather than an inference
# (bug-t-bench-slowdowns-are-quantized-by-cpu-p-state: on the E5-2620 v2 the
# 2.6/2.1 GHz boost-to-base ratio is 1.238, and the slow rows land at a median
# 1.242 — the inflation is a P-state step, not a contention continuum).
#
# A SIDE FILE, not more columns in bench.tsv, for the same reason
# record_host_epoch() gave: bench.tsv is indexed POSITIONALLY and columns 6/7
# are already uforth_sha/rss_kb on the cross-runtime rows, so a new column at 6
# would silently reinterpret every uforth row. Joined on (date, host, workload,
# level) — `date` is one timestamp per batch, so the join is exact.
BENCH_CLOCK_TSV_REL = "devdocs/progress/tstate/bench-clock.tsv"
COMPILER_SRC = "compiler/compiler.pas"
# FPC comparison (feature-testmgr-fpc-compare-and-web-dashboard): the `fpc`
# level in bench.tsv times the reference compiler on the same source so the
# dashboard can show pxx-vs-FPC. Flags mirror the Makefile bootstrap.
FPC_BIN = os.environ.get("FPC", "fpc")
# -Mobjfpc is load-bearing, not decoration: in FPC's DEFAULT mode `integer` is a
# 16-bit smallint, so a source with a literal like 1000000 is rejected outright
# ("range check error while evaluating constants") -- which silently dropped sieve
# from the comparison. pxx implements the objfpc dialect, so anything else compares
# against a language we do not claim to be.
FPC_FLAGS = ["-Mobjfpc", "-O2", "-Tlinux", "-Px86_64"]
FPC_LEVEL = "fpc"
# (name, source, canary argv, timed argv, fpc_ok) — canary mode must be
# deterministic; {tmp} expands to the bench scratch dir. fpc_ok marks sources
# in the common pascal26/FPC subset (no pxx-only units) that are ALSO compiled
# and timed under `fpc -O2` for the cross-compiler `fpc` level.
BENCH_SUITE = (
    ("mandelbrot", "examples/mandelbrot/mandelbrot.pas",
     [], ["--bench", "1600", "1200"], False),       # float compute (pxx units)
    # The same float kernel with NO units, so FPC can compile it too and the `fpc`
    # level gets a float-compute row. The example above stays as it is -- it is a
    # demo and exists to USE our libraries; a benchmark should not depend on any,
    # or a library change moves the number and nobody knows what did it.
    ("mandelbrot-p", "bench/portable/mandelbrot.pas",
     ["200", "150"], ["1600", "1200"], True),       # float compute, FPC-comparable
    ("raytracer", "examples/raytracer/raytracer.pas",
     [], ["--ppm", "{tmp}/rt.ppm", "480", "360"], False),  # call-heavy float
    # Same scene + Double kernel with only `math` (Sqrt), no image/png/hashing/
    # platform, so FPC compiles it and the `fpc` level gets a call-dense float
    # row. Canary = default 96x64 smoke (self-checks its checksum within a
    # tolerance band and Halt(1)s outside it); timed = 480x360. The demo above
    # stays as-is -- it exists to USE our image libraries; this is a fixture.
    ("raytracer-p", "bench/portable/raytracer.pas",
     [], ["480", "360"], True),                     # call-dense float, FPC-comparable
    ("sieve", "examples/primes/sieve.pas", [], [], True),   # memory-bound int, FPC-comparable
    ("nbody", "bench/portable/nbody.pas", [], [], True),   # float, FPC-comparable
    ("fib", "bench/portable/fib.pas", [], [], True),       # call-heavy int, FPC-comparable
)


def _wait_quiet():
    """Best-effort: if 1-min load per core is high, wait (up to
    BENCH_QUIET_WAIT_S) so timing does not start mid-spike. loadavg is coarse and
    averaged -- the real guard is the per-run cpu/wall check below; this just
    avoids obviously-bad starts. No-op where getloadavg is unavailable."""
    try:
        ncpu = os.cpu_count() or 1
        deadline = time.monotonic() + BENCH_QUIET_WAIT_S
        while time.monotonic() < deadline:
            if os.getloadavg()[0] / ncpu <= BENCH_QUIET_LOAD_FRAC:
                return
            time.sleep(1.0)
    except (OSError, AttributeError):
        pass


def _timed_run(argv, timeout):
    """Run argv once: (wall_secs, cpu_secs, rc, peak_rss_kb, task_mhz).

    `task_mhz` is the mean clock of the CPU the CHILD ran on, sampled while it
    ran (TaskClock) — not the box mean, which idle cores dominate. None where
    cpufreq is unavailable or the run was too short to sample.

    Uses os.wait4() — a BLOCKING reap — deliberately, and never
    `subprocess.run(..., timeout=)`.

    That kwarg was the entire "benchmark timings are quantized to a 50 ms grid"
    bug (bug-t-bench-sub-second-timings-quantized-to-50ms). Passing a timeout
    sends CPython down Popen._wait()'s POLLING path: it sleeps 0.5 ms, then
    doubles, capped at 50 ms, and checks waitpid(WNOHANG) after each nap. The
    wall time you measure is therefore not when the child exited, it is the
    next POLL WAKEUP after it exited. Cumulative wakeups land at

        0.5, 1.5, 3.5, 7.5, 15.5, 31.5, 63.5, 113.5, 163.5, 213.5, 263.5 ...

    which is exactly the grid bench.tsv shows (observed clusters 31.6-32.1,
    63.7-64.5, 113.7-114.4, 163.9-164.6, 213.x, 263.x ...). Measured proof: the
    same FPC-built sieve times 77.8-84.7 ms in a plain loop and a suspiciously
    stable 64.1-64.5 ms through the old bench_time — the harness was reporting
    the 63.5 ms wakeup, i.e. a number BELOW the true runtime, not merely a
    coarse one. 61% of all rows are sub-second, so most of the log was affected;
    on a 64 ms measurement a 50 ms grid is ±39%.

    wait4 also hands back per-child rusage for free, which replaces the old
    RUSAGE_CHILDREN differencing (that needed the driver to stay strictly
    serial to be meaningful) and yields peak RSS — the measurement
    feature-t-est-mem-from-measurement wants.

    The timeout is enforced by a watchdog thread instead, so a hung workload is
    still bounded; it just no longer taxes the measurement of every healthy run.
    """
    p = subprocess.Popen(argv, cwd=REPO, stdout=subprocess.DEVNULL,
                         stderr=subprocess.DEVNULL, stdin=subprocess.DEVNULL)
    timed_out = []

    def _watchdog():
        timed_out.append(True)
        try:
            p.kill()
        except OSError:
            pass

    wd = threading.Timer(timeout, _watchdog)
    wd.start()
    clk = TaskClock(p.pid)
    clk.start()
    t0 = time.monotonic()
    try:
        _, status, ru = os.wait4(p.pid, 0)
    finally:
        wd.cancel()
    wall = time.monotonic() - t0
    task_mhz = clk.stop()
    # We reaped the child behind Popen's back: tell it, or __del__ warns and
    # a later poll()/wait() would block on a pid that no longer exists.
    p.returncode = os.waitstatus_to_exitcode(status)
    if timed_out:
        return None, None, None, None, None
    return (wall, ru.ru_utime + ru.ru_stime, p.returncode, ru.ru_maxrss,
            task_mhz)


def cpu_mhz():
    """Mean MHz across online CPUs right now, or None where cpufreq is absent.

    None rather than a guess: a box without `cpufreq` (a VM, a container, some
    ARM boards) must record NO clock rather than a fabricated one, because the
    whole point of this column is that it is a measurement.

    THIS IS A BOX-ACTIVITY NUMBER, NOT A WORKLOAD'S CLOCK. A bench workload is
    single-threaded, so eleven of plexus' twelve CPUs sit at the ~1196 MHz
    floor (min_perf_pct=46) while the twelfth runs the benchmark: one core at
    2394 and eleven at 1196 averages 1296, and every row the first version of
    this column produced landed in 1283-1911 — the mean, never the clock the
    benchmark saw. Use task_mhz() for that. Kept, because the box mean turns
    out to be a decent contention proxy, which is a different useful thing.
    """
    vals = []
    for p in glob.glob("/sys/devices/system/cpu/cpu[0-9]*/cpufreq/"
                       "scaling_cur_freq"):
        try:
            with open(p) as f:
                vals.append(int(f.read().strip()) / 1000.0)   # kHz -> MHz
        except (OSError, ValueError):
            continue
    return sum(vals) / len(vals) if vals else None


def _cpu_of(pid):
    """Which CPU `pid` last ran on — field 39 of /proc/<pid>/stat.

    Parsed from the LAST ')' rather than by splitting the whole line: field 2
    is the comm in parentheses and may itself contain spaces or ')'.
    """
    try:
        with open("/proc/%d/stat" % pid) as f:
            data = f.read()
        after = data[data.rindex(")") + 2:].split()
        return int(after[36])           # field 39 overall = index 36 after comm
    except (OSError, ValueError, IndexError):
        return None


def _cpu_freq(cpu):
    try:
        with open("/sys/devices/system/cpu/cpu%d/cpufreq/scaling_cur_freq"
                  % cpu) as f:
            return int(f.read().strip()) / 1000.0
    except (OSError, ValueError):
        return None


def _running_pid(pid):
    """The pid in `pid`'s tree that is actually ON a CPU right now.

    Following the pid we spawned is not the same as following the WORK. `fpc`
    is a driver: it forks `ppcx64` and then blocks in wait(). A blocked task
    keeps the CPU field of wherever it last ran, so sampling it reads an IDLE
    core's clock -- and idle cores sit at the governor's floor.

    Measured on plexus, and the signature is unmistakable: of 101 long-workload
    bench rows carrying a task clock, every single row below 1700 MHz was
    `selfcompile fpc` and no other workload EVER recorded below 2000. Those
    rows claim 1285-1661 MHz while their runtimes sit in a 6333-6686 ms band --
    a 2x clock spread with a 5% time spread, which is impossible if the clock
    were the one doing the work. Verified directly: `fpc` pid 958366 forks
    `ppcx64` pid 958373, and ppcx64 is the process that compiles.

    Same failure family as the box-mean bug this replaced -- a number that
    looked entirely reasonable (low clocks on a busy box) while describing the
    wrong thing. Prefer a descendant in state R, breaking ties on accumulated
    CPU time; fall back to `pid` itself when nothing is running, which is the
    honest answer for a workload that really is blocked.
    """
    best, best_cpu_t = None, -1
    stack, seen = [pid], set()
    while stack:
        p = stack.pop()
        if p in seen:
            continue
        seen.add(p)
        try:
            with open("/proc/%d/task/%d/children" % (p, p)) as f:
                stack.extend(int(k) for k in f.read().split())
        except (OSError, ValueError):
            pass
        try:
            with open("/proc/%d/stat" % p) as f:
                after = f.read()
            after = after[after.rindex(")") + 2:].split()
            if after[0] != "R":
                continue
            cpu_t = int(after[11]) + int(after[12])   # utime + stime
        except (OSError, ValueError, IndexError):
            continue
        if cpu_t > best_cpu_t:
            best, best_cpu_t = p, cpu_t
    return best if best is not None else pid


class TaskClock(threading.Thread):
    """Sample the clock of the CPU the CHILD is actually running on.

    The question the bench series needs answered is "how fast was the core that
    ran this workload", and neither the box mean (dragged down by idle cores)
    nor the box max (under co-tenancy, that is somebody else's core) answers it.
    Follow the task instead: read where it last ran, then read THAT CPU's clock.

    Sampled rather than read once because schedutil moves the task and ramps the
    P-state during the run; a single reading at the start would catch the ramp
    rather than the steady state. Daemon thread, best-effort throughout — a box
    without cpufreq, or a child that exits between the two reads, yields no
    samples and the caller records no clock, which is the honest outcome.
    """

    PERIOD = 0.25

    def __init__(self, pid):
        super().__init__(daemon=True)
        self.pid = pid
        self.samples = []
        self._stop = threading.Event()

    def run(self):
        while not self._stop.is_set():
            cpu = _cpu_of(_running_pid(self.pid))
            if cpu is not None:
                mhz = _cpu_freq(cpu)
                if mhz is not None:
                    self.samples.append(mhz)
            self._stop.wait(self.PERIOD)

    def stop(self):
        self._stop.set()
        self.join(timeout=2.0)
        return (sum(self.samples) / len(self.samples)) if self.samples else None


def bench_time(argv, runs, timeout, label=""):
    """Min wall time over `runs` CLEAN runs, and the CPU clock it was taken at.

    A run is discarded (and replaced, up to runs+BENCH_EXTRA_TRIES attempts)
    when the child was descheduled -- wall > cpu*BENCH_CPU_WALL_MAX -- so a load
    spike is thrown away rather than recorded. If too few come back clean, the
    min over whatever did is returned and a `noisy` line is printed.

    Returns (secs, clock) -- secs None on failure/timeout. `clock` is
    (mhz, lo, hi, box_mhz): the clock during the run that PRODUCED the returned
    time, the range seen across all clean runs, and the box-wide mean at that
    run. Pairing the clock with the winning run specifically is the point: the
    reported number is a min, so the clock that explains it is the one that run
    saw, not a batch average.

    `mhz` is the clock of the CPU THE WORKLOAD RAN ON (TaskClock), which is a
    correction: the first version of this column recorded cpu_mhz(), the mean
    across all CPUs, and a single-threaded bench leaves eleven of twelve at the
    ~1196 MHz floor. Every row it produced read 1283-1911 MHz on a box whose
    busy clock is 2394 — it was measuring occupancy, not speed, and could not
    answer the question it was added for. `box_mhz` keeps that number, now
    named for what it actually is: a contention proxy.
    """
    _wait_quiet()
    max_tries = runs + BENCH_EXTRA_TRIES
    best_clean = best_any = None
    best_mhz = best_box = None
    seen = []
    clean = tries = 0
    while clean < runs and tries < max_tries:
        tries += 1
        before = cpu_mhz()
        wall, cpu, rc, _rss, task_mhz = _timed_run(argv, timeout)
        after = cpu_mhz()
        if wall is None or rc != 0:        # timeout, or the workload failed
            return None, None
        best_any = wall if best_any is None else min(best_any, wall)
        # descheduled? only judge once cpu is big enough that the ratio is signal
        #
        # NOTE this guard cannot see a SLOW run, only an INTERRUPTED one: at a
        # low P-state the task keeps the core and burns proportionally more cpu
        # time, so wall/cpu stays ~1 while the run takes 40% longer. That is why
        # the clock has to be recorded rather than inferred from this ratio.
        if cpu is not None and cpu >= BENCH_CPU_MIN_S and \
           wall > cpu * BENCH_CPU_WALL_MAX:
            continue                       # contaminated -- discard, retry
        clean += 1
        box = None
        if before is not None and after is not None:
            box = (before + after) / 2.0
        if task_mhz is not None:
            seen.append(task_mhz)
        if best_clean is None or wall < best_clean:
            best_clean, best_mhz, best_box = wall, task_mhz, box
    if best_clean is None:                 # never got a clean run
        if label:
            print("  bench %-17s NOISY 0/%d clean in %d tries (box busy?)"
                  % (label, runs, tries))
        return best_any, None
    if clean < runs and label:
        print("  bench %-17s noisy: kept %d/%d clean in %d tries"
              % (label, clean, runs, tries))
    clock = ((best_mhz, min(seen), max(seen), best_box)
             if seen and best_mhz else None)
    return best_clean, clock


def fpc_build(src, out, tmp):
    """Compile `src` with FPC into `out` (units to `tmp`). Returns True on a
    clean build, False otherwise. Silent — the caller reports."""
    r = subprocess.run([FPC_BIN] + FPC_FLAGS + ["-FU" + tmp, "-FE" + tmp,
                        "-o" + out, src], cwd=REPO, capture_output=True)
    return r.returncode == 0 and os.path.exists(out)


def bench_prev(tsv, host):
    """Latest recorded ms per (workload, level) for this host."""
    prev = {}
    try:
        with open(tsv) as f:
            for ln in f:
                c = ln.rstrip("\n").split("\t")
                if len(c) >= 6 and c[1] == host:
                    try:
                        prev[(c[3], c[4])] = float(c[5])
                    except ValueError:
                        pass
    except OSError:
        pass
    return prev


STABLE_ROOT_REL = "stable_linux_amd64"
STABLE_DEFAULT_REL = STABLE_ROOT_REL + "/default"
PIN_STATE_REL = ".testmgr/pin-state.json"   # untracked scratch, like live.json


def _pin_paths():
    d = os.path.join(REPO, STABLE_DEFAULT_REL)
    return {"dir": d,
            "latest": os.path.join(d, "stable_latest"),
            "pinned_file": os.path.join(d, "stable_pinned"),
            "pinned_link": os.path.join(d, "pinned"),
            "builtin": os.path.join(d, "builtin"),
            "log": os.path.join(d, "pin.log"),
            "version": os.path.join(d, "VERSION")}


def _git(*a):
    return subprocess.run(["git"] + list(a), cwd=REPO, capture_output=True,
                          text=True)


def apply_pin_atomic(p, sha):
    """Flip the pin. Either it completed, or the tree is untouched.

    `make pin` is four separate mutations -- copy the binary, move the symlink,
    append pin.log, `rm -rf builtin` then repopulate it -- and a SIGINT between
    any two leaves a pin nobody can reason about. The `rm -rf` is the sharp one:
    interrupted there, the pinned compiler resolves `uses builtin` against a
    directory that is empty or half-written, and every consumer of $(PXX_STABLE)
    silently builds against the wrong RTL.

    So: stage everything OUTSIDE the live names (slow, fully interruptible --
    an abort here deletes a staging directory and nothing else), then block
    SIGINT/SIGTERM and do only renames. Every step in the critical section is
    rename(2) or an append, the whole of it is microseconds, and the signals
    that arrive during it are delivered after it, not into the middle of it.
    """
    stage = os.path.join(p["dir"], ".pin-staging.%d" % os.getpid())
    old_builtin = os.path.join(p["dir"], ".pin-old-builtin.%d" % os.getpid())
    shutil.rmtree(stage, ignore_errors=True)
    os.makedirs(stage)
    try:
        # --- interruptible: build the whole new pin off to the side ---
        shutil.copy2(p["latest"], os.path.join(stage, "stable_pinned"))
        sbuiltin = os.path.join(stage, "builtin")
        os.makedirs(sbuiltin)
        srcs = sorted(glob.glob(os.path.join(REPO, "compiler/builtin/*.pas")))
        if not srcs:
            raise RuntimeError("no compiler/builtin/*.pas to freeze")
        for s in srcs:
            shutil.copy2(s, sbuiltin)
        newsha = hashlib.sha256(
            open(os.path.join(stage, "stable_pinned"), "rb").read()).hexdigest()
        try:
            with open(p["pinned_link"], "rb") as f:
                oldsha = hashlib.sha256(f.read()).hexdigest()[:12]
        except OSError:
            oldsha = "none"
        try:
            with open(p["version"]) as f:
                ver = f.read().strip()
        except OSError:
            ver = "?"
        line = ("%s  pinned v%s  %s  (was %s)  %s\n"
                % (time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
                   ver, newsha, oldsha, sha))
        # --- uninterruptible: renames only ---
        blocked = {signal.SIGINT, signal.SIGTERM}
        signal.pthread_sigmask(signal.SIG_BLOCK, blocked)
        try:
            os.replace(os.path.join(stage, "stable_pinned"), p["pinned_file"])
            tmplink = os.path.join(p["dir"], ".pinned.new.%d" % os.getpid())
            os.symlink("stable_pinned", tmplink)
            os.replace(tmplink, p["pinned_link"])   # atomic symlink swap
            have_old = os.path.isdir(p["builtin"])
            if have_old:
                os.rename(p["builtin"], old_builtin)
            os.rename(sbuiltin, p["builtin"])
            with open(p["log"], "a") as f:
                f.write(line)
        finally:
            signal.pthread_sigmask(signal.SIG_UNBLOCK, blocked)
        shutil.rmtree(old_builtin, ignore_errors=True)
        return newsha, len(srcs)
    finally:
        shutil.rmtree(stage, ignore_errors=True)


PIN_TIER_COST = {"quick": "~30s", "limited": "several minutes",
                 "full": "up to an hour — the whole cross-target matrix"}


def watcher_is_down():
    """Is Track T PROVEN down? `twatch --status` exit 1 is the documented test.

    Not "slow" and not "feels stale" — CLAUDE.md is explicit that those two
    commands are what answer it, so this asks rather than guesses. Any error
    reaching it counts as NOT down: a pin should not silently escalate to a
    long gate because a subprocess failed to launch.

    FETCH FIRST. `--status` reads the LOCAL tstate/, which CLAUDE.md already
    warns "reports your own checkout's staleness" without a fetch — and a dev
    checkout is stale most of the time. So the rare-exception escalation fired
    on the COMMON path: measured 2026-08-14, a pin ran >10 minutes on --tier
    limited (into the uforth differential, 900s timeout) with the repo lock
    held, while Track T was UP the whole time. It was killed as a hang, twice.

    The fetch is read-only, touches no working tree, and is bounded — and if it
    cannot run (offline, no remote, slow link) the answer is NOT-down, so the
    failure direction stays the cheap one: being wrong that way costs a matrix
    sweep Track T does anyway, being wrong the other way costs every lane
    minutes. bug-t-testmgr-pin-escalates-on-a-stale-local-tstate.
    """
    fetched = False
    try:
        fetched = subprocess.run(
            ["git", "fetch", "--quiet", "origin", "master"], cwd=REPO,
            capture_output=True, timeout=45).returncode == 0
    except (OSError, subprocess.SubprocessError):
        pass
    if not fetched:
        print("testmgr: could not fetch origin — treating Track T as UP "
              "(not escalating the pin gate; a stale local tstate/ cannot "
              "prove the watcher is down)", file=sys.stderr, flush=True)
        return False
    try:
        return subprocess.run([sys.executable,
                               os.path.join(REPO, "tools/twatch.py"),
                               "--status"], cwd=REPO,
                              capture_output=True, timeout=60).returncode == 1
    except (OSError, subprocess.SubprocessError):
        return False


def pin_gate_tier(explicit, down):
    """Which tier gates a pin. Split out so both directions are testable.

    Defaults to QUICK, because `tools/gate.sh quick` is what CLAUDE.md names as
    THE pin gate. It used to default to `full`, which reintroduced through the
    gate exactly the cost the 2026-08-09 stabilize-fast decision removed through
    stabilize — 2305 jobs with the repo lock held, blocking every other lane —
    and two operators killed it as a hang because nothing said what it was doing
    (bug-t-testmgr-pin-gates-with-the-full-tier-by-default).

    The one escalation is the documented exception: when Track T is PROVEN down
    nothing else is sweeping the matrix, so breadth has to come from somewhere.
    `limited` rather than `full` — enough to be worth the wait, still not a
    release gate. Explicit --tier always wins, in both directions.
    """
    if explicit:
        return explicit
    return "limited" if down else "quick"


def run_pin(args):
    """Gate, stabilize, pin -- scheduled, resource-aware and INTERRUPTIBLE.

    feature-t-testmgr-owns-pinning-interruptible. `tools/gate.sh` is the pin
    gate, not the dev loop; the dev loop is `make compiler/pascal26` plus your
    repro. Pinning is the one step that must stay properly gated, because
    stable_linux_amd64/default/pinned is the ground Track B and every
    $(PXX_STABLE) consumer builds on: a red master is cheap and recoverable, a
    bad pin poisons another lane for hours.

    DELIBERATELY NOT A WATCHER CAPABILITY. The ticket asks this be decided
    explicitly rather than allowed to leak in: face 1 of Track T writes ONLY
    tstate/, and pinning writes the stable tree. So `--pin` is an operator
    command run on a dev box, and twatch never invokes it. Keeping the daemon's
    write scope to one directory is worth more than the convenience.
    """
    p = _pin_paths()
    sha = _git("rev-parse", "HEAD").stdout.strip()
    if not os.path.exists(p["latest"]):
        print("testmgr --pin: no %s yet — run `make stabilize-fast` first"
              % os.path.relpath(p["latest"], REPO), file=sys.stderr)
        return 1
    dirty = _git("status", "--porcelain", "--", "compiler/").stdout.strip()
    if dirty and not args.force:
        print("testmgr --pin: compiler/ has uncommitted changes — pinning them "
              "would bless a binary built from sources nobody can check out:\n%s"
              % dirty[:500], file=sys.stderr)
        print("         commit them, or --force if you mean it.", file=sys.stderr)
        return 1

    # Resumability is cheap because the expensive half is skippable, not
    # because the pin is checkpointed: a gate that already passed for THIS sha
    # with a clean tree does not need re-running, and stabilize-fast is ~35s.
    # (stabilize-fast, not stabilize -- user, 2026-08-09: all-target
    # verification belongs to a RELEASE, not to a pin.)
    state_path = os.path.join(REPO, PIN_STATE_REL)
    prior = {}
    try:
        with open(state_path) as f:
            prior = json.load(f)
    except (OSError, ValueError):
        pass
    gated = prior.get("gated_sha") == sha and not dirty

    if gated and not args.force:
        print("testmgr --pin: gate already green for %s (%s) — skipping it"
              % (sha[:12], prior.get("gated_at", "?")), flush=True)
    else:
        down = watcher_is_down() if not args.tier else False
        tier = pin_gate_tier(args.tier, down)
        # Say what is about to happen and roughly how long. Silence for minutes
        # is what got the old default killed twice as a hang — a UX defect
        # independent of which tier is correct.
        announce = ("testmgr --pin: gate — tier %s at %s (%s)%s"
                    % (tier, sha[:12],
                       PIN_TIER_COST.get(tier, "duration unknown"),
                       "; Track T is DOWN, so nothing else is sweeping the "
                       "matrix — pass --tier quick to override" if down else ""))
        print(announce, flush=True)
        # ...and to stderr as well. This line already flushed, but stdout is a
        # PIPE under every caller that matters (a gate script, an agent's
        # subprocess) and the reader typically only shows it at exit — so the
        # one message that would have explained a ten-minute wait arrived after
        # the wait, or not at all when the run was killed as a hang. stderr is
        # the channel that reaches a watching human mid-run.
        if tier != "quick":
            print(announce, file=sys.stderr, flush=True)
        # A child, so the gate keeps the process-group teardown twatch.kill_child
        # relies on. It INHERITS this process's lock rather than taking one:
        # --force here used to mean "the lock is mine, proceed" and was executed
        # as "kill the holder", i.e. this process
        # (bug-t-testmgr-pin-force-kills-its-own-parent).
        env = dict(os.environ, **{LOCK_INHERIT_ENV: str(os.getpid())})
        rc = subprocess.run([sys.executable, os.path.abspath(__file__),
                             "--tier", tier], cwd=REPO, env=env).returncode
        if rc != 0:
            print("testmgr --pin: gate RED (rc %d) — nothing pinned, tree "
                  "untouched" % rc, file=sys.stderr)
            return rc
        os.makedirs(os.path.dirname(state_path), exist_ok=True)
        with open(state_path, "w") as f:
            json.dump({"gated_sha": sha, "gated_at": utcnow_iso()}, f)
        print("testmgr --pin: gate GREEN", flush=True)

    print("testmgr --pin: stabilize-fast (~40s — self → next → fixedpoint, "
          "byte-identical)", flush=True)
    if subprocess.run(["make", "stabilize-fast"], cwd=REPO).returncode != 0:
        print("testmgr --pin: stabilize-fast FAILED — nothing pinned",
              file=sys.stderr)
        return 1

    print("testmgr --pin: applying the pin (uninterruptible from here — "
          "microseconds)", flush=True)
    newsha, nbuiltin = apply_pin_atomic(p, sha)

    # `make pin` must git-add the stable tree -- a recorded past miss: an
    # automated pin that skips it produces a pin nobody else can see.
    add = _git("add", "-u", STABLE_ROOT_REL)
    if add.returncode != 0:
        print("testmgr --pin: WARNING git add failed: %s" % add.stderr.strip(),
              file=sys.stderr)
    _git("add", STABLE_DEFAULT_REL + "/builtin")
    staged = _git("diff", "--cached", "--name-only", "--",
                  STABLE_ROOT_REL).stdout.split()
    print("testmgr --pin: pinned %s (%d builtin source(s) frozen), %d file(s) "
          "STAGED — commit them, they are the pin"
          % (newsha[:12], nbuiltin, len(staged)), flush=True)
    return 0


def utcnow_iso():
    return time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime())


def run_bench():
    import socket
    if not build_compiler():
        sys.exit("testmgr: --bench needs a working compiler")
    cc = os.path.join(REPO, COMPILER)
    host = re.sub(r"[^A-Za-z0-9_-]", "-",
                  socket.gethostname().split(".")[0])
    sha = subprocess.run(["git", "rev-parse", "HEAD"], cwd=REPO,
                         capture_output=True, text=True).stdout.strip()[:12]
    date = time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime())
    tsv = os.path.join(REPO, BENCH_TSV_REL)
    out_tsv = os.environ.get("TESTMGR_BENCH_TSV", tsv)   # twatch: detached
    prev = bench_prev(tsv, host)                          # checkout writes
    # Disposed via atexit rather than a try/finally around this whole function:
    # run_bench() has several early `return`s, and a bench dir is the single
    # largest /tmp consumer on this box (768 MB across 20 leaked rounds before
    # this was fixed) — on a tmpfs box that is RAM the scheduler is counting on.
    tmp = tempfile.mkdtemp(prefix="tbench-")              # elsewhere
    atexit.register(shutil.rmtree, tmp, ignore_errors=True)
    timeout = 120 * float(os.environ.get("TESTMGR_TIME_SCALE", "1"))
    fpc_present = shutil.which(FPC_BIN) is not None
    if not fpc_present:
        print("  bench: fpc not found — skipping the `fpc` comparison level")
    rows, slow, red, clocks = [], [], [], []
    mhz_max = None
    try:
        with open("/sys/devices/system/cpu/cpu0/cpufreq/cpuinfo_max_freq") as f:
            mhz_max = int(f.read().strip()) / 1000.0
    except (OSError, ValueError):
        pass

    def record(name, lvl, secs, clock=None):
        ms = round(secs * 1000, 1)
        rows.append("%s\t%s\t%s\t%s\t%s\t%s" % (date, host, sha, name, lvl, ms))
        old = prev.get((name, lvl))
        note = ""
        if old and ms > old * (1 + BENCH_SLOW_PCT / 100.0):
            note = "  SLOW (was %sms)" % old
            slow.append("%s %s %s -> %sms" % (name, lvl, old, ms))
        if clock:
            mhz, lo, hi, box = clock
            # box_mhz APPENDED, never inserted: this file is joined positionally
            # like bench.tsv, and a new column in the middle silently
            # reinterprets every existing row (the trap that put this data in a
            # side file to begin with).
            clocks.append("%s\t%s\t%s\t%s\t%.0f\t%.0f\t%.0f\t%s"
                          % (date, host, name, lvl, mhz, lo, hi,
                             "%.0f" % box if box is not None else ""))
            # Say it at the time. A row taken off boost is not wrong, but it is
            # not comparable to one taken on boost, and the number alone has
            # never told anyone which it was.
            if mhz_max and mhz < mhz_max * 0.97:
                note += "  [%.0f MHz, %.0f%% of max]" % (mhz, 100.0 * mhz / mhz_max)
        print("  bench %-12s %-4s %8.1fms%s" % (name, lvl, ms, note), flush=True)

    for name, src, canary, timed, fpc_ok in BENCH_SUITE:
        ref = None
        for lvl in BENCH_LEVELS:
            b = os.path.join(tmp, name + lvl.replace("-", "_"))
            if subprocess.run([cc, lvl, src, b], cwd=REPO,
                              capture_output=True).returncode != 0:
                print("  bench %-12s %-4s COMPILE-FAIL" % (name, lvl))
                red.append("%s %s compile" % (name, lvl))
                continue
            argv = [b] + [a.format(tmp=tmp) for a in canary]
            try:
                c = subprocess.run(argv, cwd=REPO, capture_output=True,
                                   stdin=subprocess.DEVNULL, timeout=timeout)
                got = (c.returncode, c.stdout)
            except subprocess.TimeoutExpired:
                got = None
            if lvl == "-O0":
                ref = got
            if got is None or ref is None or got != ref:
                print("  bench %-12s %-4s CANARY-DIFF vs -O0" % (name, lvl))
                red.append("%s %s canary" % (name, lvl))
                continue
            dt, clk = bench_time([b] + [a.format(tmp=tmp) for a in timed],
                                 BENCH_RUNS, timeout,
                                 label="%s %s" % (name, lvl))
            if dt is None:
                red.append("%s %s run" % (name, lvl))
                continue
            record(name, lvl, dt, clk)

        # fpc comparison level: same source under the reference compiler. Not
        # a regression signal (RED) if it fails — FPC just may not accept a
        # source, and its absence is fine; only pxx levels gate.
        if fpc_ok and fpc_present:
            fb = os.path.join(tmp, name + "_fpc")
            if not fpc_build(src, fb, tmp):
                print("  bench %-12s %-4s FPC-COMPILE-FAIL" % (name, FPC_LEVEL))
            else:
                argv = [fb] + [a.format(tmp=tmp) for a in canary]
                try:
                    c = subprocess.run(argv, cwd=REPO, capture_output=True,
                                       stdin=subprocess.DEVNULL, timeout=timeout)
                    got = (c.returncode, c.stdout)
                except subprocess.TimeoutExpired:
                    got = None
                # canary on exit code only — stdout may differ in float
                # formatting between the two RTLs even when both are correct.
                if got is None or ref is None or got[0] != ref[0]:
                    print("  bench %-12s %-4s FPC-CANARY-DIFF vs -O0"
                          % (name, FPC_LEVEL))
                else:
                    dt, clk = bench_time([fb] + [a.format(tmp=tmp)
                                                 for a in timed],
                                         BENCH_RUNS, timeout,
                                         label="%s %s" % (name, FPC_LEVEL))
                    if dt is not None:
                        record(name, FPC_LEVEL, dt, clk)

    # self-compile: the memory-bound big-program case. Timed = an -OL-built
    # compiler compiling the compiler source; canary = every stage's output
    # for a fixed input must be byte-identical (optimizing the compiler must
    # not change what it emits).
    # THREE RED ROWS, ONE DEFECT — the thing this loop got wrong on 2026-08-19.
    # `ref_out` is the -O0 build's output, and it is the baseline every other
    # level is diffed against. When the -O0 BUILD failed, ref_out stayed None,
    # so -O2 and -O3 both reported CANARY-DIFF vs -O0 — against a baseline that
    # was never produced. One failure, three red rows, and the reader cannot
    # tell "the levels disagree" (an optimizer bug) from "there was nothing to
    # compare against" (the baseline is missing). A diff against a missing
    # operand is the asserts-nothing family in its most literal form.
    #
    # So the baseline's ABSENCE is tracked separately from its VALUE, and a
    # missing baseline is reported as exactly that, once per level, without the
    # word DIFF anywhere near it.
    ref_out = None
    ref_ok = False           # did -O0 produce a baseline at all?
    for lvl in BENCH_LEVELS:
        stage = os.path.join(tmp, "p26" + lvl.replace("-", "_"))
        if subprocess.run([cc, lvl, COMPILER_SRC, stage], cwd=REPO,
                          capture_output=True).returncode != 0:
            print("  bench %-12s %-4s COMPILE-FAIL" % ("selfcompile", lvl))
            red.append("selfcompile %s compile" % lvl)
            continue
        hello = os.path.join(tmp, "hello" + lvl.replace("-", "_"))
        subprocess.run([stage, "test/hello.pas", hello], cwd=REPO,
                       capture_output=True)
        try:
            with open(hello, "rb") as f:
                out = f.read()
        except OSError:
            out = None
        if lvl == "-O0":
            ref_out = out
            ref_ok = out is not None
        if not ref_ok:
            # NOT a diff: there is no baseline. Named so the -O0 row is the one
            # anybody investigates, and so a level that is fine does not get
            # counted as a second and third optimizer defect.
            print("  bench %-12s %-4s NO-BASELINE (-O0 produced none; this "
                  "level was NOT compared)" % ("selfcompile", lvl))
            red.append("selfcompile %s no-baseline" % lvl)
            continue
        if out is None:
            print("  bench %-12s %-4s CANARY-MISSING (this level's build "
                  "emitted nothing to compare)" % ("selfcompile", lvl))
            red.append("selfcompile %s canary-missing" % lvl)
            continue
        if out != ref_out:
            print("  bench %-12s %-4s CANARY-DIFF vs -O0 (%d bytes vs %d) — "
                  "optimizing the compiler changed what it emits"
                  % ("selfcompile", lvl, len(out), len(ref_out)))
            red.append("selfcompile %s canary" % lvl)
            continue
        dt, clk = bench_time([stage, COMPILER_SRC,
                              os.path.join(tmp, "selfout")],
                             BENCH_SELF_RUNS, timeout * 5,
                             label="selfcompile %s" % lvl)
        if dt is None:
            red.append("selfcompile %s run" % lvl)
            continue
        record("selfcompile", lvl, dt, clk)

    # selfcompile `fpc` level: time the REFERENCE compiler compiling the same
    # compiler source (the historic vs-FPC compile-speed metric, now per-SHA).
    # No canary — FPC emits its own binary; this measures compile throughput.
    if fpc_present:
        ftmp = os.path.join(tmp, "fpc_self")
        os.makedirs(ftmp, exist_ok=True)
        argv = ([FPC_BIN] + FPC_FLAGS + ["-FU" + ftmp, "-FE" + ftmp,
                 "-o" + os.path.join(ftmp, "p26_fpc"), COMPILER_SRC])
        if subprocess.run(argv, cwd=REPO, capture_output=True).returncode != 0:
            print("  bench %-12s %-4s FPC-COMPILE-FAIL" % ("selfcompile",
                                                           FPC_LEVEL))
        else:
            dt, clk = bench_time(argv, BENCH_SELF_RUNS, timeout * 5,
                                 label="selfcompile %s" % FPC_LEVEL)
            if dt is not None:
                record("selfcompile", FPC_LEVEL, dt, clk)

    if rows:
        os.makedirs(os.path.dirname(out_tsv), exist_ok=True)
        fresh = not os.path.exists(out_tsv) or not os.path.getsize(out_tsv)
        with open(out_tsv, "a") as f:
            if fresh:
                f.write("# date\thost\tsha\tworkload\tlevel\tms\n")
            f.write("\n".join(rows) + "\n")
    if clocks:
        # Same temp-file dance as the rows when running under twatch: the tree
        # is detached there, and both files are tracked.
        out_clk = (out_tsv + ".clock" if out_tsv != tsv
                   else os.path.join(REPO, BENCH_CLOCK_TSV_REL))
        os.makedirs(os.path.dirname(out_clk), exist_ok=True)
        fresh = not os.path.exists(out_clk) or not os.path.getsize(out_clk)
        with open(out_clk, "a") as f:
            if fresh:
                f.write("# date\thost\tworkload\tlevel"
                        "\tmhz\tmhz_lo\tmhz_hi\tbox_mhz\n")
            f.write("\n".join(clocks) + "\n")
    print("bench: %d rows -> %s%s%s" %
          (len(rows), out_tsv,
           "  SLOW: " + "; ".join(slow) if slow else "",
           "  RED: " + "; ".join(red) if red else ""), flush=True)
    return 1 if red else 0


# ------------------------------------------------------------------ main ---
# ------------------------------------------------------------ cpu budget ---
# How many cores a run may keep busy. The default is "the box" (nproc + 1 --
# see admit_ok), because the historical deployment was a DEDICATED watcher box.
# plexus stopped being one on 2026-08-20, when borg's PSU died and the watcher
# box became the human's workstation, so a run now has to leave a share behind.
#
# Two mechanisms, and they are not redundant:
#
#   * the ADMISSION budget (core_budget) is what actually shapes the run: the
#     scheduler stops starting jobs once their learned core usage sums past it,
#     so the run simply stays smaller. Cheap and self-correcting.
#   * the cgroup CPUQuota on our own scope is the BACKSTOP, for when the
#     learned figures are wrong -- a job that forks its own `make -j`, a shard
#     that spawns qemu, anything whose cost we mis-measured. Admission cannot
#     see inside a job; the kernel can. Same division of labour as MemoryMax
#     in reexec_scoped(): heuristics keep the run healthy, the cgroup makes the
#     bad case survivable rather than a frozen desktop.
#
# Note what is NOT here: no timeout compensation. Lowering the budget makes the
# run NARROWER, not slower -- each job gets at least the contention it had at
# cap=nproc*2 -- so per-job budgets stay as they are. (TESTMGR_LOAD_SCALE falls
# out of hard_cap and drops with it, which is the correct direction.)
def core_budget(max_cores, nproc):
    """Cores a run may keep busy. 0/None = the whole box (the old behaviour).

    Never raises the ceiling: a value above the box is clamped, so
    `--max-cores 64` on a 12-core box is not a licence to oversubscribe.
    """
    whole = float(nproc) + 1.0
    try:
        want = float(max_cores or 0)
    except (TypeError, ValueError):
        want = 0.0
    if want <= 0:
        return whole
    return max(1.0, min(want, whole))


def load_scale(hard_cap, budget, nproc):
    """TESTMGR_LOAD_SCALE: how much to stretch scripts' INNER per-item timeouts.

    Historically just hard_cap/ncpu — the oversubscription this run imposes on
    itself, which is what starves a qemu-user conformance shard's per-program
    `timeout` and false-REDs the whole shard with exit 124.

    A core budget lowers hard_cap, so the old formula would TIGHTEN those inner
    budgets on exactly the box where that is least safe: we budget cores
    because somebody else is on the machine, and their load is invisible to
    hard_cap. So a throttled run keeps at least the generosity it had at full
    width (nproc/budget: half the box, twice the patience). Never below 1 --
    this only ever extends a budget, never shortens one.
    """
    ncpu = float(nproc or 1)
    shared = ncpu / budget if (budget and budget <= ncpu) else 1.0
    return max(1.0, hard_cap / ncpu, shared)


def scope_cpu_args(budget, nproc):
    """systemd-run properties enforcing `budget` cores, or [] if unthrottled.

    CPUQuota is the hard ceiling and its unit is ONE CPU, not the box: six
    cores of a twelve-core machine is `CPUQuota=600%`, and writing the 50% that
    "half the box" suggests would hand the run half of a single core -- a 12x
    throttle wearing the right label, which is the kind of mistake that reads
    as "the watcher got slow" for a week. Verified against cpu.max: 600% lands
    as 600000/100000.

    CPUWeight is the other half and is genuinely a fraction: it lowers our
    share of what is LEFT when the box is contended, because the quota alone
    would still let us fight the human's build for the unreserved half at equal
    weight, and the whole point of the budget is that they win that fight. Jobs
    already run at nice 10, which cgroup v2 ignores across cgroups -- the
    weight is what carries that intent up to the scope.
    """
    ncpu = float(nproc or 1)
    if budget >= ncpu:                  # not throttled: leave the scope alone
        return []
    frac = max(0.05, budget / ncpu)
    return ["-p", "CPUQuota=%d%%" % max(5, int(round(budget * 100))),
            "-p", "CPUWeight=%d" % max(10, int(round(frac * 100)))]


def reexec_scoped(cpu_props=()):
    """Re-exec ourselves inside a memory- (and optionally cpu-) capped scope.

    This is the guard that makes a desktop freeze structurally impossible: a
    runaway job is killed by the kernel INSIDE our own cgroup, so the rest of
    the box never enters reclaim.  It does not replace the admission/watchdog
    heuristics — those keep the run healthy — it is the backstop for when they
    are wrong (2026-07-12: they were, and the box needed a hard reset).

    MemorySwapMax is the important half.  With swap uncapped, the cgroup does
    not hit MemoryMax; it just pushes anon pages to disk and thrashes, which
    is exactly the livelock we are trying to prevent — the kernel only OOMs
    when reclaim FAILS, and swapping means reclaim keeps "succeeding".

    Degrades to a plain unscoped run wherever systemd-run is unusable (no user
    session, container, CI), so callers need no setup.
    """
    if os.environ.get("TESTMGR_SCOPED") == "1":
        return
    if not shutil.which("systemd-run"):
        return
    try:                        # is there a usable user session bus?
        probe = subprocess.run(
            ["systemd-run", "--user", "--scope", "--quiet", "true"],
            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=10)
        if probe.returncode != 0:
            return
    except (OSError, subprocess.SubprocessError):
        return
    total = meminfo().get("MemTotal", 0)
    if not total:
        return
    cap = int(total * SCOPE_MAX_FRAC)
    if cap < SCOPE_MIN_ABS:                 # small box: lift toward the floor,
        cap = min(SCOPE_MIN_ABS, int(total * 0.75))   # but never past 75% of it
    # a shared/small box (twatch limited/restricted profile) can pin a HARD
    # ceiling below the fraction-of-total default, so the watcher never claims
    # more than its share. Only ever LOWERS the cap, never raises it above the
    # box-proportional default.
    mem_cap_mb = os.environ.get("TESTMGR_MEM_CAP_MB")
    if mem_cap_mb:
        try:
            cap = min(cap, int(mem_cap_mb) << 20)
        except ValueError:
            pass
    os.environ["TESTMGR_SCOPED"] = "1"
    print("testmgr: scoped — MemoryMax=%dM MemorySwapMax=%dM%s"
          % (cap >> 20, SCOPE_SWAP_MAX >> 20,
             " " + " ".join(p for p in cpu_props if p != "-p")
             if cpu_props else ""), flush=True)
    try:
        os.execvp("systemd-run", [
            "systemd-run", "--user", "--scope", "--quiet",
            "-p", "MemoryMax=%d" % cap,
            "-p", "MemorySwapMax=%d" % SCOPE_SWAP_MAX,
            *cpu_props,
            sys.executable, os.path.abspath(__file__), *sys.argv[1:]])
    except OSError:             # exec failed: run unscoped rather than not at all
        os.environ.pop("TESTMGR_SCOPED", None)
        print("testmgr: scope failed, running unscoped", flush=True)


class _RejectRepeat(argparse.Action):
    """Fail on a repeated flag instead of silently keeping the last value.

    A last-wins flag does not error and does not warn -- it produces a correct
    answer to a question nobody asked, and the run's own `jobs=N` line is the
    only place the discrepancy shows. That makes it the same family as a gate's
    wrapper exit code: honest, and about something else.
    """

    def __call__(self, parser, namespace, values, option_string=None):
        if getattr(namespace, self.dest, None) is not None:
            parser.error(
                f"{option_string} given more than once. It takes a single "
                f"value; repeating it would silently keep only the last. "
                f"Use one glob that matches what you want, or run the tool "
                f"once per job.")
        setattr(namespace, self.dest, values)


def run_heartbeat_age(repo):
    """Seconds since that repo's run.lock last beat, or None if it never has.

    ONE home for the question, because --status and --kill-orphans both ask it
    and for a while only one of them did -- see the note in the --status block.
    """
    try:
        with open(os.path.join(repo, ".testmgr", "run.lock")) as f:
            beat = json.load(f).get("heartbeat", 0)
    except (OSError, ValueError):
        return None
    return (time.time() - beat) if beat else None


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--tier", choices=sorted(TIERS))
    ap.add_argument("--quick", action="store_true",
                    help="shorthand for --tier quick: the per-fix gate, the only "
                         "tier a dev lane runs (Track T sweeps the rest against "
                         "the pushed sha). Combines with --pin, which then has a "
                         "fixed tier and cannot escalate.")
    ap.add_argument("--pin", action="store_true",
                    help="gate, stabilize-fast and PIN, as one interruptible "
                         "operation: SIGINT leaves either a completed pin or an "
                         "untouched tree. Operator command on a dev box — the "
                         "watcher daemon never pins (it writes only tstate/)")
    ap.add_argument("--bench", action="store_true",
                    help="tracked benchmark run: fixed suite at -O0/-O2/-O3, "
                         "canary-checked then timed, rows appended to "
                         "tstate/bench.tsv (serial, ~2-3 min)")
    ap.add_argument("--jobs", type=int, help="fixed concurrency cap (else adaptive)")
    ap.add_argument("--max-cores", type=float,
                    # A box that is somebody's workstation wants the budget on
                    # EVERY run, not only the watcher's: export it once from a
                    # profile and dev gates inherit it too.
                    default=float(os.environ.get("TESTMGR_MAX_CORES") or 0),
                    help="cores this run may keep busy (default: the whole "
                         "box). Shapes admission AND pins a cgroup CPUQuota, "
                         "so it holds even for a job that forks its own -j. "
                         "For a box someone also WORKS on: --max-cores 6 on 12 "
                         "cores leaves half the machine responsive.")
    ap.add_argument("--serial", action="store_true", help="PAR=1: one job at a time")
    ap.add_argument("--fail-fast", action="store_true",
                    help="first red kills the run (inner-loop mode)")
    ap.add_argument("--deadline", type=float, default=None,
                    help="global wall-clock budget, seconds (default 3600, "
                         "scaled up when --max-cores throttles the run)")
    ap.add_argument("--list", action="store_true", help="print job table and exit")
    # REJECT a repeated --job rather than silently taking the last. Plain
    # argparse discards every earlier value before any testmgr code runs, so
    # `--job a --job b --job c` ran ONE job and reported `jobs=1 ... 1/1 pass
    # GREEN` -- a completely honest verdict about a job the caller had not asked
    # about alone, which reads exactly like three passing. Diagnosed by frankT
    # (who named the fix: reject, do not take the last); hit independently by
    # frankB hours later while wiring five per-arch jobs, which is what this
    # costs when it is not enforced. Appending is deliberately NOT offered here:
    # that would invent multi-job semantics the selector does not have. Ask for
    # a glob, or run the tool once per job.
    ap.add_argument("--job", metavar="GLOB", action=_RejectRepeat,
                    help="run only jobs whose name matches (fnmatch), or "
                         "'src:<path>' to select by SOURCE FILE — stable across "
                         "renumbering, unlike target#NN; lets a watcher bisect "
                         "one failing job in isolation. May be given ONCE: a "
                         "repeat is an error, never a silent last-wins")
    ap.add_argument("--report-json", metavar="PATH",
                    help="write machine-readable per-job results (twatch)")
    ap.add_argument("--resume", metavar="PATH",
                    help="carry the results of an ABORTED earlier slice of this "
                         "same tier (a partial report written by twatch); jobs "
                         "already decided there are not re-run. Discarded "
                         "unless the compiler rebuilds byte-identical")
    ap.add_argument("--inject-hang", action="store_true",
                    help="add a sleep-loop job to prove hang handling")
    ap.add_argument("--force", action="store_true",
                    help="kill a live run in this repo and take over (default is "
                         "to refuse: two runs starve each other on the memory gates)")
    ap.add_argument("--status", action="store_true",
                    help="is a run live in this repo, or anywhere on this box? "
                         "(systemd-scoped runs do NOT appear in pstree)")
    ap.add_argument("--older-than", type=float, default=30, metavar="MIN",
                    help="--kill-orphans: age floor in minutes (default 30)")
    ap.add_argument("--kill-orphans", action="store_true",
                    help="kill every testmgr on this box — the detached runs whose "
                         "shell/agent is gone but which keep running and starving "
                         "new runs")
    args = ap.parse_args()

    # --quick IS --tier quick, resolved here so that EVERY later reader sees a
    # tier that was chosen explicitly. That matters most for --pin: it picks its
    # gate tier from watcher_is_down() when no tier was given, which reads the
    # LOCAL tstate/ and escalates to minutes on a stale checkout — the failure
    # the no-full-suite hook refuses. A fixed tier cannot escalate.
    if args.quick:
        if args.tier and args.tier != "quick":
            ap.error("--quick and --tier %s conflict — pass one or the other"
                     % args.tier)
        args.tier = "quick"

    if args.status or args.kill_orphans:
        state, info = lock_state()
        if state == "free":
            print("testmgr: no run in THIS repo (%s)" % REPO)
        else:
            ago = int(time.time() - info.get("started", time.time()))
            beat = int(time.time() - info.get("heartbeat", 0))
            print("testmgr: %s run in this repo — pid %d, tier %s, up %dm%02ds, "
                  "heartbeat %ds ago" % (state.upper(), info.get("pid", -1),
                                         info.get("tier", "?"), ago // 60,
                                         ago % 60, beat))
            if state == "stale":
                print("         (stale: the next run reaps it automatically)")

        # Box-wide: these do NOT show up in pstree (systemd-scoped, see
        # find_runs()), so this is the only way anyone can see them.
        runs = find_runs()
        if runs:
            print("\ntestmgr: %d run(s) on this box — NOT visible in pstree "
                  "(systemd-scoped, reparented to pid 1):" % len(runs))
            # Say PER RUN whether it is beating, and only then talk about
            # orphans. Until 2026-09-12 the orphan paragraph below was printed
            # UNCONDITIONALLY for every scoped run, so a live tier with a
            # 10-second-old heartbeat was described as "an orphan ... holds
            # memory" with a kill command attached. Reported by the Track T seat
            # on borg, which read it, did not believe it, and waited the run out
            # -- anyone who believed it would have killed the Track T watcher
            # mid-tier. The orphan TEST already existed directly below in
            # --kill-orphans, whose own comment says "Detached is NOT orphaned --
            # EVERY scoped run is detached by design"; --status simply never
            # asked it. Asking the same question in both places is the fix, not a
            # softer wording: a diagnostic that asserts a condition it has not
            # checked, and attaches a DESTRUCTIVE remedy, is the hazard-block
            # failure mode -- obeying it produces no signal that it was wrong.
            stale = 0
            for pid, repo, tier, age in runs:
                mine = " <- this repo" if repo == REPO else ""
                beat = run_heartbeat_age(repo)
                if beat is None:
                    why = "  NO heartbeat (old testmgr, or dead)"
                    stale += 1
                elif beat >= HEARTBEAT_STALE:
                    why = "  heartbeat %dm STALE" % (int(beat) // 60)
                    stale += 1
                else:
                    why = "  heartbeat %ds ago — it IS working" % int(beat)
                print("  pid %-8d %-32s tier %-10s up %dm%02ds%s%s"
                      % (pid, repo, tier, int(age) // 60, int(age) % 60, mine,
                         why))
            if stale:
                print("\n  %d of the above %s not beating. An orphan (its agent/"
                      "shell is gone) keeps\n  running to its deadline and holds "
                      "memory, which starves every new run's\n  admission. Reap "
                      "with: tools/testmgr.py --kill-orphans (it re-checks each "
                      "one\n  and keeps anything that is beating or under "
                      "--older-than)."
                      % (stale, "is" if stale == 1 else "are"))
            else:
                print("\n  All of the above are BEATING, i.e. working. A scoped "
                      "run is DETACHED BY\n  DESIGN — detached is not orphaned. "
                      "Nothing to reap; do NOT run --kill-orphans\n  expecting it "
                      "to find something here.")
        if args.kill_orphans:
            # "Detached" is NOT "orphaned" -- EVERY scoped run is detached by
            # design, including the twatch daemon's and other agents' live runs.
            # Killing those would be far worse than the leak we are fixing. A run
            # is an orphan only if it is not actually SCHEDULING any more: its own
            # repo's lock has stopped beating. Plus an age floor, so a run that is
            # merely mid-build (heartbeat starts at lock acquisition, but an old
            # testmgr predating locks writes none at all) is never shot on sight.
            n = skipped = 0
            for pid, repo, tier, age in runs:
                if pid == os.getpid():
                    continue
                beat = run_heartbeat_age(repo)
                alive = beat is not None and beat < HEARTBEAT_STALE
                if alive:
                    print("  keep  pid %-8d %s — heartbeat fresh, it IS working"
                          % (pid, repo))
                    skipped += 1
                    continue
                if age < args.older_than * 60:
                    print("  keep  pid %-8d %s — only %dm old (< --older-than %dm); "
                          "may be an old testmgr with no lock, or mid-build"
                          % (pid, repo, int(age) // 60, args.older_than))
                    skipped += 1
                    continue
                kill_run(pid, "orphan: no heartbeat, up %dm (%s, tier %s)"
                         % (int(age) // 60, repo, tier))
                n += 1
            print("testmgr: reaped %d, kept %d" % (n, skipped))
        return 0

    if args.pin:
        # The repo lock is held for the WHOLE pin, gate included: a concurrent
        # tier run would rebuild compiler/pascal26 under stabilize-fast's feet.
        if not acquire_lock(args.force):
            return 2
        atexit.register(release_lock)
        # A pin outlives HEARTBEAT_STALE easily (gate + stabilize-fast), and a
        # lock that never beats is reaped as wedged by ANY reader — including,
        # before this, its own gate child. Liveness is a property of the
        # process, so the pin must beat like a tier run does.
        start_heartbeat("pin")
        return run_pin(args)
    if args.bench:
        # deliberately unscoped: --bench appends to the tracked timing series in
        # tstate/bench.tsv, and it is serial, so it was never the thing that ate
        # the box.  Don't perturb a history that spans hundreds of rows.
        return run_bench()
    if not args.tier:
        ap.error("--tier is required (unless --bench or --pin); "
                 "--quick is the shorthand for --tier quick")

    # --list does no work; TESTMGR_NO_SCOPE=1 is the escape hatch (self-tests)
    if not args.list and os.environ.get("TESTMGR_NO_SCOPE") != "1":
        reexec_scoped(scope_cpu_args(              # does not return if it scopes us
            core_budget(getattr(args, "max_cores", 0), os.cpu_count() or 1),
            os.cpu_count() or 1))

    # One run per repo. Acquired AFTER reexec_scoped (which replaces the
    # process) so the pid in the lock is the one that actually schedules, and
    # before build_compiler() so two runs cannot race on the same binary.
    if not args.list and not acquire_lock(args.force):
        return 2
    atexit.register(release_lock)
    start_heartbeat(args.tier)

    # A compiler we cannot build is a VERDICT, not an absence of one. Exiting
    # rc=1 here made the watcher log "no report — infra problem, not recording a
    # verdict" and move on: the sha stayed untested, nothing went red, nobody was
    # told, and there was nothing to bisect. A broken self-host must be as loud
    # as a broken test — louder, since everything else rests on it.
    if not build_compiler():
        return report_build_failure(args)

    jobs = generate(args.tier)
    if args.job:
        jobs = [j for j in jobs if job_selected(j, args.job)]
        if not jobs:
            sys.exit("testmgr: no jobs match --job %r" % args.job)
        for j in jobs:      # deps may have been filtered out: drop them
            j.deps = [d for d in j.deps if d in jobs]

    # the FPC canary skips (not fails) where FPC isn't installed — the watcher
    # box need not have it, exactly like an unfetched corpus tree
    if not shutil.which(FPC_BIN):
        for j in jobs:
            if j.target == "fpc-bootstrap":
                j.status = "skip"
                j.skip_reason = SKIP_TOOL_ABSENT + " %s is not on PATH" % FPC_BIN
    # self-skip jobs whose corpus tree is absent (twatch-setup contract:
    # "corpus jobs self-skip"); recipes with their own guard never get here
    absent, nabsent = {}, 0
    for j in jobs:
        unguarded = "\n".join(ln for ln in j.lines
                              if not CORPUS_GUARD_RE.search(ln))
        missing = sorted({(root, m)
                          for rx, root, _ in CORPUS_ROOTS
                          for m in rx.findall(unguarded)
                          if not os.path.isdir(os.path.join(REPO, root, m))})
        if missing:
            j.status = "skip"
            # Name the tree(s), not just the fact. "corpus absent" sends the
            # reader to the setup docs; "corpus absent: external/c-testsuite"
            # sends them to the one command that fixes it.
            j.skip_reason = SKIP_CORPUS_ABSENT + " %s" % ", ".join(
                "%s/%s" % (root, m) for root, m in missing)
            nabsent += 1
            for key in missing:
                absent[key] = absent.get(key, 0) + 1
    # A skipped corpus job is INVISIBLE in a green verdict — the run looks just
    # as green as one that actually ran it.  That is how the i386/arm32/riscv32
    # c-conformance reds hid on a box without c-testsuite.  So say it loudly,
    # up front, with the one command that fixes it.
    if absent:
        print(corpus_warning(absent, nabsent), flush=True)
    # ...and the same for instructions the host does not implement. Only jobs
    # still standing: a corpus-absent job is already skipped for a reason that
    # names the one command that fixes it, and this one never can be.
    # AN INSTRUMENTED BUILD VOIDS THE FIXEDPOINT'S PREMISE, so the job is
    # skipped with a reason rather than allowed to fail. selfhost-fixedpoint
    # asserts that the fixedpoint reached from `pinned` is byte-identical to the
    # binary under test; with PXXFLAGS set the binary under test is deliberately
    # a different program, so the assertion cannot hold and its failure says
    # nothing about the tree. Measured on seven 2026-08-31: under
    # -dPXX_HEAP_DEBUG it failed exactly as designed, contributing a false RED
    # to a run whose entire subject was heap poisoning.
    #
    # It did NOT cause that run's 211 unrun jobs -- NOTHING depends on it. Those
    # came from test-core#00 (1685 dependents) being killed on budget, which is
    # what INSTRUMENTED_TIME_FACTOR addresses. Two independent defects with one
    # symptom, and blaming the cascade on the job that visibly failed would have
    # been a plausible wrong story with a red next to it.
    #
    # This is the corpus/HOST_CAPS argument once more: a prerequisite that
    # cannot be satisfied should announce itself, not be reported as a defect
    # in the code. The guard itself is correct and is NOT weakened — it is
    # inapplicable, which is a different thing, and the reason says which.
    instrumented = os.environ.get("PXXFLAGS", "").strip()
    if instrumented:
        for j in jobs:
            if j.target == "selfhost-fixedpoint" and j.status != "skip":
                j.status = "skip"
                j.skip_reason = (
                    SKIP_INSTRUMENTED_BUILD + " PXXFLAGS=%s — a byte-identity "
                    "fixedpoint against the uninstrumented `pinned` seed "
                    "cannot hold by construction, so this job's premise is "
                    "void rather than violated" % instrumented)
    hostflags = host_cpu_flags()
    for j in jobs:
        if j.status == "skip":
            continue
        for rx, cap, human in HOST_CAPS:
            if cap in hostflags or not hostflags:
                continue
            if any(rx.search(ln) for ln in j.lines):
                j.status = "skip"
                j.skip_reason = (SKIP_HOST_CAP_ABSENT + " %s — this CPU does "
                                 "not implement %s, so the job cannot pass on "
                                 "this box and a red would be permanent"
                                 % (cap, human))
                break
    # ...and the same for an emulator that is not installed at all. Ordered
    # after the CPU guard for the same reason that one is ordered after the
    # corpus guard: a job already skipped has a reason, and the FIRST reason is
    # the actionable one.
    apply_host_tool_skips(jobs, missing_emulators())
    apply_esp_skips(jobs, missing_esp_prereqs())
    apply_host_lib_skips(jobs)
    for j in jobs:
        j.deps = [d for d in j.deps if d.status != "skip"]
    if args.inject_hang:
        hang = Job("injected-hang", 0, ["while :; do :; done"])
        hang.cls = "unit"
        hang.timeout = 10       # small: prove the per-job timeout kill path
        jobs.append(hang)

    if args.list:
        for j in jobs:
            print("%-32s %-12s %2d lines  %s%s" %
                  (j.name, j.cls, len(j.lines), j.src,
                   "  deps:" + ",".join(d.name for d in j.deps) if j.deps else ""))
        print("total: %d jobs" % len(jobs))
        return 0

    before = fsheadroom.probe(TESTTMP)
    sweep_orphan_tmp()                  # reclaim dead runs' scratch first
    os.makedirs(RUN_TMP, exist_ok=True)
    os.makedirs(JOB_TMP, exist_ok=True)
    atexit.register(drop_run_tmp)       # ...and never become one ourselves
    # SAY HOW MUCH ROOM THERE IS, on every run, before anything can consume any.
    #
    # At the START and not the end: a run that dies BECAUSE it filled the disk
    # has usually had its artefacts reaped by the time it dies, so an end-of-run
    # reading comes back healthy for exactly the run that was not. And on every
    # run, healthy or not -- the number is only useful as a series, and a field
    # that appears only when something is wrong cannot show an approach.
    HEADROOM["at_start"] = fsheadroom.row(TESTTMP)
    print("testmgr: scratch %s" % fsheadroom.describe(TESTTMP), flush=True)
    if before and HEADROOM["at_start"]["fs_inodes_free"] is not None:
        freed = (HEADROOM["at_start"]["fs_inodes_free"] or 0) - (before["inodes_free"] or 0)
        if freed > 1000:
            print("testmgr: the orphan sweep reclaimed %d inode(s)" % freed,
                  flush=True)
    why = fsheadroom.low(fsheadroom.probe(TESTTMP))
    if why:
        # INFRA, not a red, and it must SAY SO -- this is the whole point of the
        # group. On 2026-09-07 this condition produced ~290 rows of
        # `infra ... no report (rc=1)` over ten hours, each one indistinguishable
        # from a code bug, and settling it took a human on the box with `df -i`.
        # Refusing here costs the same ten hours of breadth and spends them
        # saying why, which is the difference between an outage and a diagnosis.
        print("testmgr: REFUSING to start — %s is too tight: %s"
              % (TESTTMP, why), flush=True)
        print("testmgr: this is an INFRA condition, not a verdict about the "
              "sources; free space under %s and re-run (tools/reap_tmp.sh)"
              % TESTTMP, flush=True)
        write_infra_report(args, "scratch filesystem too tight: %s" % why)
        return 2
    # Snapshot BEFORE calibrate(), so even calibration measures the binary the
    # jobs will actually use. repo_sha0 is kept only to report how often a
    # concurrent rebuild happens — the frequency is the signal that says whether
    # this snapshot and the PXX_TMP split actually fixed the race.
    snap_path, snap_sha = snapshot_compiler()
    repo_sha0 = file_sha256(os.path.join(REPO, "compiler/pascal26"))
    # …and the SOURCES, for the same reason and with the same shape.
    #
    # The snapshot above pins the BINARY so a mid-run rebuild is structurally
    # harmless. Nothing pinned the TREE, and tools/compiler_srchash.sh reads the
    # live one — so a `git pull --rebase` mid-run moves the sources out from
    # under a stamp written before job one, and every srchash job fails. Measured
    # 2026-09-01: seven job groups RED (test-nilpy, test-float-determinism,
    # test-emit-obj, test-i386, test-aarch64, test-arm32, test-selfcompile-odiff),
    # none of it real, and the failure text names a hash script rather than
    # anything the author had changed — so it reads as a regression in whatever
    # they just landed.
    #
    # The asymmetry was invisible precisely BECAUSE the binary case was solved so
    # thoroughly: a reader who knows the run owns the bytes it tested assumes it
    # owns the sources too. DETECTION, not prevention — pinning the tree would
    # mean copying it, and the useful thing is that the run SAYS its input moved
    # instead of leaving a human to recognise the fingerprint.
    tree_state0 = repo_tree_state()
    if snap_path:
        print("testmgr: compiler snapshot %s (sha256 %s)"
              % (snap_path, (snap_sha or "?")[:12]), flush=True)
    # Resume AFTER the compiler exists and its bytes are known: the whole
    # validity question is "is this the same binary", and it cannot be asked
    # before build_compiler() has run.
    carried, resume_note = [], None
    if args.resume:
        carried, resume_note = load_resume(args.resume, args.tier,
                                           snap_sha or repo_sha0)
        print("testmgr: %s" % resume_note, flush=True)
        carried = apply_resume(jobs, carried) if carried else []
        if carried:
            print("testmgr: resume — carrying %d job(s), running %d"
                  % (len(carried),
                     len([j for j in jobs
                          if j.status not in ("skip", "carried")])), flush=True)
    scale = calibrate()
    # propagate to child scripts with their own inner `timeout` calls
    os.environ["TESTMGR_TIME_SCALE"] = "%.2f" % scale
    os.environ["TESTMGR_TMP"] = RUN_TMP     # for tool scripts' own scratch
    logdir = tempfile.mkdtemp(prefix="testmgr-")
    # "carried" as well as "skip": a job resumed from an aborted earlier slice
    # is already decided, and handing it to the Manager would re-run the very
    # work the resume exists to save.
    run_jobs = [j for j in jobs if j.status not in ("skip", "carried")]
    mgr = Manager(run_jobs, args, scale, logdir)
    # Live-concurrency factor for scripts whose INNER per-item timeouts starve
    # under the full parallel matrix (qemu-user conformance shards especially:
    # a single slow program crosses its per-program budget and false-REDs the
    # whole shard with exit 124 — regression-testmgr-conformance-shard-timeout-
    # under-load). TESTMGR_TIME_SCALE is an idle hardware probe and stays ~1 on
    # a fast box, so it never captures this; cap/cores does. Never below 1 (only
    # ever extends a budget, never shortens it).
    os.environ["TESTMGR_LOAD_SCALE"] = "%.2f" % load_scale(
        mgr.hard_cap, mgr.core_budget, os.cpu_count() or 1)
    nskip = sum(1 for j in jobs if j.status == "skip")
    ncarried = sum(1 for j in jobs if j.status == "carried")
    print("testmgr: tier=%s jobs=%d%s%s cap=%d%s scale=%.2f logs=%s"
          % (args.tier, len(run_jobs),
             " skip=%d(pre-run: corpus or tool absent)" % nskip if nskip else "",
             " carried=%d(resumed)" % ncarried if ncarried else "",
             mgr.hard_cap,
             (" cores<=%.0f/%d" % (mgr.core_budget, mgr.nproc)
              if mgr.core_budget <= mgr.nproc else ""),
             scale, logdir), flush=True)
    # Say what the job environment dropped, in the same log as the verdicts it
    # could change. A stripped environment that nobody announced is exactly the
    # silent-degradation shape this run is otherwise full of guards against.
    envnote = env_strip_report(run_jobs)
    if envnote:
        print(envnote, flush=True)
    report_mem_floor()
    pin0 = None
    if any(j.pin_built for j in run_jobs):
        # `j.pin_built`, not `j.target in PIN_BUILT_TARGETS`: the target list is
        # a coarse fallback for shell-out recipes, while pin_built is the
        # per-job fact (see Job.__init__). Asking the coarse question here is
        # how a pin-built job outside the named targets would go unannounced.
        report_pin_identity()
        pin0 = pin_identity()
    t0 = time.monotonic()
    rc = mgr.run()
    wall = time.monotonic() - t0
    save_metrics(mgr.metrics)
    ldone, ltotal, lpct = live_progress(mgr.jobs)
    write_json_atomic(LIVE_PATH, {
        "ts": time.time(), "tier": args.tier, "pct": lpct,
        "done": ldone, "total": ltotal,
        "elapsed": round(wall, 1), "eta": 0, "running": [],
        "red": [j.name for j in jobs if j.status in ("fail", "timeout")],
        "verdict": "GREEN" if rc == 0 else
                   "INTERRUPTED" if rc == 130 else "RED"})

    # ---- deterministic fixed-order report ----
    print("\n== testmgr report (tier %s, %.1fs wall) ==" % (args.tier, wall))
    first_fail = None
    slow = []
    for j in jobs:                       # generation order == report order
        dur = (j.t1 - j.t0) if j.t0 and j.t1 else 0.0
        note = ""
        if j.exp_dur and j.status == "pass" and dur > max(5.0, j.exp_dur * 4):
            note = "  SLOW (expected %.1fs)" % j.exp_dur
            slow.append(j.name)
        # A job that PASSED while eating most of its budget is the interesting
        # case, and nothing said so before: it becomes a red on the next slow
        # day, and that red then looks like a regression at whatever commit
        # happened to be under test. Naming the headroom while it is still green
        # is the only cheap moment to notice
        # (bug-t-a-timeout-bisects-to-an-innocent-commit).
        if j.status == "pass" and j.timeout and dur > 0.8 * j.timeout:
            note += "  NEAR BUDGET (%.0fs of %.0fs)" % (dur, j.timeout)
        # And on an actual timeout, say what the budget WAS. "(timeout)" alone
        # sends the reader looking for a hang; the number distinguishes a job
        # that overran a 90s budget by a hair from one that is genuinely stuck.
        if j.status == "timeout" and j.timeout:
            note += "  budget was %.0fs" % j.timeout
            la = getattr(j, "loadavg", None)
            if la is not None:
                note += ("  load %.1f on %d cores%s"
                         % (la, mgr.nproc,
                            " — CO-TENANT LOAD, triage the box before the tree"
                            if la > mgr.nproc * 1.5 else ""))
            # ...and what we already knew it needed. A budget alone reads as a
            # hang; budget-beside-expectation is what distinguishes "stuck" from
            # "this job has been growing for weeks". lib-test#src:test/crtl_exp2.c
            # spent three days being triaged as a regression while its own EWMA
            # sat above its class budget, unprinted.
            if j.exp_dur:
                note += ", expected %.0fs" % j.exp_dur
        # advisory reds are reported, but they are a NOTICE for the owning
        # track — not part of the gate, and not "the first failure"
        # SKIP outranks NOTICE. An advisory job that did not run was rendering
        # as NOTICE -- "advisory and not pass" is true of a skip -- so the FPC
        # canary on a box without fpc printed in the vocabulary of a canary
        # that ran and found drift. Caught by forcing the skip end-to-end
        # rather than by reading this expression, which looks right.
        state = ("SKIP" if j.status == "skip"
                 else "NOTICE" if j.advisory and j.status != "pass"
                 else "FLAKY" if j.flaky
                 else j.status.upper())
        if j.flaky:
            note += "  (flaked, passed on attempt %d)" % j.attempts
        print("  %-8s %-32s %-12s %6.1fs  %s%s" %
              (state, j.name, j.cls, dur, j.src, note))
        # A red arrives carrying its subject, in the line the triager is
        # already reading. Printing it elsewhere -- a summary, a separate
        # section, another file -- is how the `prio:` field failed to reach
        # reds in the first place.
        if j.status in ("fail", "timeout"):
            subj = job_subject(j)
            if subj:
                print("           ^ SUBJECT %s: %s"
                      % (subj, SUBJECT_NOTE.get(
                          subj, "declared by the test; no triage note "
                                "registered for this subject")))
        if j.status in ("fail", "timeout") and not j.advisory \
                and first_fail is None:
            first_fail = j
    npass = sum(1 for j in jobs if j.status == "pass")
    # RECOMPUTED, not the pre-run `nskip`. That one is counted before the
    # Manager runs, so it misses every job that skipped itself DURING the run
    # -- those stayed in the denominator and were never named, which made a
    # self-skipping job look like a job that ran and did not pass. Two
    # different silences, one variable.
    skips = skip_summary(jobs)
    nskip = skips["count"]
    _recon = corpus_reconciliation(jobs)
    if _recon:
        print("  " + _recon)
    flaky = [j.name for j in jobs if j.flaky]
    # Jobs that never ran because a job they DEPEND on failed are counted and
    # named separately. Without this the summary read "0/167 pass" for a run
    # where exactly ONE job failed and 166 were never attempted -- literally
    # true, and it invites the reader to go looking for 167 broken tests.
    # Measured on the lib-test target, whose 166 jobs all carry
    # deps:lib-test#00. The per-job lines already said SKIPPED; only the
    # headline lied by omission.
    nblocked = sum(1 for j in jobs if j.status == "skipped")
    # Jobs teardown() killed mid-flight. Named for the same reason as nblocked:
    # they sit in the denominator, so "1/2778 pass" with nothing else said
    # invites the reader to believe 2777 tests are broken. They are not judged
    # and are absent from the report, so this line is the ONLY place they are
    # visible at all.
    ntorn = sum(1 for j in jobs if j.status == "interrupted")
    print("  %d/%d pass%s%s%s%s%s" % (npass, len(jobs) - nskip - ncarried,
                                    (", %d skip (%d a coverage hole)"
                                     % (nskip, skips["coverage_holes"])
                                     if skips["coverage_holes"] else
                                     ", %d skip" % nskip) if nskip else "",
                                    ", %d carried from an aborted earlier slice"
                                    % ncarried if ncarried else "",
                                    ", %d killed mid-run, no verdict" % ntorn
                                    if ntorn else "",
                                    ", %d not run (a job they depend on failed)"
                                    % nblocked if nblocked else "",
                                    ", %d flaky (passed on retry)" % len(flaky) if flaky else ""))
    if flaky:
        print("  flaky (recovered on retry, NOT red): %s" % " ".join(flaky))
    # Name them, grouped, the way the red list is named. A count tells a reader
    # that something did not run; only the names say WHICH signal is missing,
    # and "every conformance shard and every real program" is a different fact
    # from "50 jobs". The 2026-08-26 sweep is the case: 1.6% of jobs, and it
    # happened to be the entire answer to "do real programs still work".
    if skips["count"]:
        print("  SKIPPED (did not run; scored passlike, NOT counted as red):")
        for why, names in skips["by_reason"].items():
            shown = " ".join(names[:6])
            more = "" if len(names) <= 6 else "  ...+%d more" % (len(names) - 6)
            print("    %s\n      %s%s" % (why, shown, more))
    print_est_mem_accuracy(jobs)
    # Co-tenancy belongs in the REPORT, not just the scrollback: twatch turns
    # this text into a tstate report someone reads days later while deciding
    # whether a red is real. "The box was shared" is the first thing that
    # triage needs and the last thing it used to be told.
    for j, budget in getattr(mgr, "outgrown", []):
        print("  NOTE %s is measured at %.0fs against a %.0fs `%s` budget — it "
              "was given %.0fs here so it can pass at all, but a job past its "
              "class wants splitting or reclassifying, not a bigger number"
              % (j.sel or j.name, j.exp_dur, budget, j.cls, j.timeout))
    if mgr.peer_repos:
        print("  NOTE this run shared the box with another clone's testmgr "
              "(%s) — long jobs got %.0fx timeouts and kills were retried; "
              "expect longer durations than a solo run"
              % (", ".join(sorted(mgr.peer_repos)), PEER_TIME_FACTOR))
    # repeat the banner at the END too: on a 1000-job run the startup one has
    # long scrolled away, and this is the line someone reads before believing
    # a GREEN
    if absent:
        print(corpus_warning(absent, nabsent))
    if first_fail:
        print("\n-- first failure: %s (%s)%s --" %
              (first_fail.name, first_fail.status,
               " — " + first_fail.src if first_fail.src else ""))
        print("-- commands --")
        for ln in first_fail.lines:
            print("  " + ln)
        if first_fail.logpath and os.path.exists(first_fail.logpath):
            print("-- log (%s) --" % first_fail.logpath)
            with open(first_fail.logpath, errors="replace") as f:
                sys.stdout.write(f.read())
    # ---- provenance: did the binary the jobs used change underneath them? ----
    # A run that used binary A for its first 200 jobs and binary B for the rest
    # has no honest single verdict, so it gets INVALID rather than GREEN or RED
    # — a red from a mixed run is exactly as untrustworthy as a green, and
    # auto-filing a regression from one manufactures phantom-red noise.
    snap_sha_end = file_sha256(snap_path) if snap_path else None
    repo_sha1 = file_sha256(os.path.join(REPO, "compiler/pascal26"))
    invalid = bool(snap_path and snap_sha and snap_sha_end
                   and snap_sha != snap_sha_end)
    # With the snapshot in place the repo binary moving is HARMLESS — that is
    # the whole point — so it is reported, not fatal. Without a snapshot it is
    # the real thing and must invalidate.
    repo_moved = bool(repo_sha0 and repo_sha1 and repo_sha0 != repo_sha1)
    if repo_moved and not snap_path:
        invalid = True
    if repo_moved:
        print("testmgr: NOTE compiler/pascal26 changed during this run "
              "(%s -> %s)%s" % (repo_sha0[:12], repo_sha1[:12],
                                " — jobs ran against the snapshot, results stand"
                                if snap_path else ""), flush=True)
    # The tree, re-read. Unlike the binary this is NOT harmless: the srchash
    # jobs read the live tree and there is no snapshot standing between them
    # and it, so a moved tree means their failures are about the move.
    tree_state1 = repo_tree_state()
    if tree_state0 and tree_state1 and tree_state0 != tree_state1:
        print("testmgr: WARNING the source tree MOVED during this run "
              "(%s -> %s)" % (tree_state0, tree_state1), flush=True)
        print("testmgr:   Jobs running tools/compiler_srchash.sh compare the "
              "live tree against a stamp written before job one, so any "
              "srchash/self-compile failure in this run is about the move and "
              "not about the code. Re-run on a frozen tree before believing a "
              "RED. (A mid-run rebuild is harmless — the binary is snapshotted "
              "— but a pull or commit is not.)", flush=True)
    # THE PIN, re-read. $(PXX_STABLE) is a symlink and `make pin` moves it, so
    # a pin landing mid-run splits the pin-built jobs across two stables while
    # the banner above states one version for all of them. lib-test reds are
    # exactly the class whose triage question is "was it a lib change, or is the
    # pin stale relative to what lib/ expects?" -- the question the banner
    # exists to answer at a glance -- and it would have answered with a version
    # half those jobs never used.
    #
    # DETECTION, not prevention: snapshotting the pinned binary the way the
    # HEAD-built one is snapshotted would be stronger, but it is 27MB per run
    # and the pin's whole purpose is to be the one binary every lane shares.
    # Say what happened.
    pin1 = pin_identity() if pin0 else None
    pin_moved = bool(pin0 and pin1 and pin0 != pin1)
    # SELECTOR, not name. twatch keys jobs by job_key() -- the stable
    # `lib-test#src:<file>` selector -- because `lib-test#42` is a positional
    # index into the target's recipe lines and renumbers when a line is
    # inserted. Emitting names here would produce a list twatch matches nothing
    # against, i.e. a guard that runs and silently never fires.
    pin_straddled = ([j.sel or j.name for j in jobs if j.pin_built]
                     if pin_moved else [])
    if pin_moved:
        # Deliberately NOT invalid=True. The compiler snapshot invalidates the
        # whole run because every job used it; the pin is used by a bounded set
        # (191 of the full tier's 3057 jobs, all lib-test, measured 2026-08-26).
        # Invalidating 3057 results because lib-test straddled a pin trades a
        # small wrong claim for a large lost one.
        print("testmgr: PIN MOVED MID-RUN (v%s %s -> v%s %s). The %d pin-built "
              "job(s) are UNATTRIBUTABLE — some built with the old stable, some "
              "with the new. Every other result stands."
              % (pin0[0], pin0[1], pin1[0], pin1[1], len(pin_straddled)),
              flush=True)
    if rc == 0 and carried_red(carried):
        rc = 1
    verdict = verdict_for(rc, invalid)
    if invalid:
        print("testmgr: INVALID — the compiler changed mid-run (%s -> %s). "
              "This run's PASS/FAIL cannot be attributed to one binary."
              % ((snap_sha or repo_sha0 or "?")[:12],
                 (snap_sha_end or repo_sha1 or "?")[:12]), flush=True)
    print("\ntestmgr: %s" % verdict)
    if args.report_json:
        rep = {"tier": args.tier, "wall": round(wall, 1), "scale": round(scale, 2),
               # The two ratios BEHIND that scale. Without them a published
               # `scale: 1.0` cannot be told from a probe that never ran.
               "probe": dict(PROBE_RATIOS),
               "verdict": verdict,
               # the binary these results came from, so a report's provenance is
               # identifiable after the fact instead of inferred from timestamps
               "compiler_sha256": snap_sha or repo_sha0,
               "compiler_changed_mid_run": repo_moved,
               # The pin the pin-built jobs used, and whether it stayed put.
               # `pin_straddled` names the jobs whose results cannot be
               # attributed to one stable, so twatch can decline to open a
               # regression on them the way it declines on INVALID -- without
               # discarding the other ~2900 results.
               "pin": ("v%s %s" % pin0) if pin0 else None,
               "pin_changed_mid_run": pin_moved,
               "pin_straddled": pin_straddled,
               "slow": slow,
               # ALWAYS present, both of them, so a consumer can test the field
               # instead of pattern-matching `wall` against a deadline it has to
               # guess. The guess was wrong the moment --deadline started
               # scaling with the core budget: a completed run at 6 of 12 cores
               # lands near 4000s, which any `wall >= 3595` heuristic reads as a
               # teardown. `timed_out` is the honest signal; `deadline` lets a
               # reader see how close a completed run came.
               "timed_out": bool(getattr(mgr, "timed_out", False)),
               "deadline": round(float(args.deadline), 1),
               # Jobs this run never decided — never launched, or killed
               # mid-flight by the teardown. They are omitted from "jobs" (see
               # below), so without this count their absence is invisible and a
               # partial run looks complete.
               "unreached": sum(1 for j in jobs
                                if j.status in ("skipped", "interrupted")),
               # Jobs that RAN NOTHING but scored as passlike. `unreached`
               # above covers the ones a teardown never decided; this covers
               # the ones the harness or the recipe declined, which is the
               # worse case precisely because it is not an anomaly -- it is a
               # normal, quiet, green-looking outcome. Without it a run that
               # covered 3031 of 3081 jobs publishes the same shape as one that
               # covered 3081.
               "skips": skip_summary(jobs),
               "flaky": [j.name for j in jobs if j.flaky],
               # "sel": the STABLE way to name this job again later (twatch
               # bisects and files tickets on it).  j.name is a positional
               # index that renumbers whenever a test is inserted above it.
               "selfhost_red": mgr.selfhost_red,
               # What the resume did, ALWAYS present when --resume was passed,
               # including the do-nothing case: a discard rate is only visible
               # if the discards are recorded where a consumer already looks.
               "resume": ({"carried": len(carried), "note": resume_note}
                          if args.resume else None),
               # Only jobs that actually RAN. A self-host abort leaves the rest
               # "skipped" (never launched) — distinct from "skip" (corpus
               # absent, a real pass-equivalent outcome). Emitting them would be
               # wrong in both directions: twatch maps "skip"->pass, so they
               # would either launder into passes or, as the literal "skipped",
               # read as a mass RED. Omitting them lets twatch's merge keep each
               # job's previous verdict, which is the honest answer for a job
               # this run never attempted.
               "jobs": [report_job(j) for j in reportable(jobs)] + carried}
        # Room on the scratch filesystem, AS SAMPLED AT RUN START. On a green
        # run this is one boring field; on the run that dies it is the whole
        # diagnosis, and it has to be here for the boring ones or there is no
        # series to see an approach in.
        rep.update(HEADROOM.get("at_start") or fsheadroom.row(TESTTMP))
        rep["fs_at"] = "start"
        with open(args.report_json, "w") as f:
            json.dump(rep, f, indent=1)
    return rc


if __name__ == "__main__":
    sys.exit(main())
