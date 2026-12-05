---
title: "gate: GATE_JOBS did not cap the testmgr steps"
status: done
owner: claude-dupwt
prio: 40
area: tooling
created: 2026-12-05
found-by: poke (22 pascal26 at once during a GATE_JOBS=3 gate)
---

GATE_JOBS capped only gate.sh's two xargs pools; `testmgr --tier quick`
sizes itself from the CPU count unless TESTMGR_MAX_CORES is set, so a
GATE_JOBS=3 gate still ran up to 22 compilers on plexus. gate.sh now exports
TESTMGR_MAX_CORES=$GATE_JOBS when GATE_JOBS is set and TESTMGR_MAX_CORES is
not. testmgr's core budget also stretches inner timeouts, so a low cap does
not false-red slow rows.
