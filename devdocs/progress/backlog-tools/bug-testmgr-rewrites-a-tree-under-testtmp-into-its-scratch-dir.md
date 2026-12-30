---
slug: bug-testmgr-rewrites-a-tree-under-testtmp-into-its-scratch-dir
title: "testmgr: a checkout under /data/tmp fails test-quick#34, because its own path is rewritten into the scratch dir"
track: T
prio: 30
type: bug
status: backlog
owner: ""
created: 2026-12-30
found-by: claude-cxx
summary: "In a worktree at /data/tmp/pxx-cxx-wt7, test-quick#34 fails with `cannot read input file: /data/tmp/testmgr-scratch-N/pxx-cxx-wt7/test/quick_canary_argv0.pas`; the same job is GREEN in ~/pxx-pinchk at the same commit. The row uses $(CURDIR), and the checkout's path begins with TESTTMP (/data/tmp), so it seems the TESTTMP-to-scratch rewrite also hits CURDIR. Not checked in the code yet."
---

# What happens

Seen 2026-12-30 on 59c3798682 plus a lib/rtl-only commit:

    cd /data/tmp/pxx-cxx-wt7
    PXX_ALLOW_FULL_SUITE=1 python3 tools/testmgr.py --tier quick --jobs 1 --job 'test-quick#34'
    -> pascal26: error: cannot read input file:
       /data/tmp/testmgr-scratch-252787/pxx-cxx-wt7/test/quick_canary_argv0.pas
    -> testmgr: RED

The same command in ~/pxx-pinchk at the same commit is GREEN.

The row is Makefile ~53720:

    cd $(TESTTMP) && PXX_HOME=$(CURDIR) ./cliux_pxx $(CURDIR)/test/quick_canary_argv0.pas ...

# Guess, unchecked

testmgr gives each run its own scratch directory, `TESTTMP/testmgr-scratch-<pid>`
(tools/testmgr.py ~1178), and maps TESTTMP into it. A checkout whose path
starts with TESTTMP is mapped with it, so CURDIR points into the scratch
directory, where there is no test/. Several worktrees live under /data/tmp,
so tools/gate.sh quick is RED there for a reason that has nothing to do with
the change being gated.

# Done when

A worktree under /data/tmp gates the same as one under ~, or testmgr refuses
such a checkout with a clear message.
