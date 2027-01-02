---
summary: "C and Pascal tests wrote fixed names in /tmp, so two runs at once could disturb each other"
type: task
prio: 30
track: T
status: done
---
# Tests with fixed names in /tmp

They use $TESTMGR_TMP or $TESTTMP now, and tools/testmgr_hardcoded_tmp_devtest.py knows that an mkstemp template or a
name with the process id is unique. The Nil Python tests on its list are left to that track.
