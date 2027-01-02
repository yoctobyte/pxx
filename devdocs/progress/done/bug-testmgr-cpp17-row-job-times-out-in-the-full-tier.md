# testmgr: the cpp17 row job (test-core, src test/cpp17/parse_cases.cpp +70) always times out in the full tier

Reported by seven's Track T session, 2027-01-01: "test/cpp17/parse_cases.cpp
always times out, also alone". Baseline dd60c04858 (14 red), seven
~/testing/trackt/results/20261231-102701-dd60c04858/report.json:
test-core#2155, status timeout, step_i 5 of the Makefile block.

It is not parse_cases.cpp: the job is the whole cpp17 Makefile block, named
after its first source. Step 5 is the `for t in cpp_static_namespace ...;
do` row loop: every cpp17 test (about 850 on 1 Jan) compiled with pxx
--cxx17 and g++, run and compared, one after another. The row grows with
each landed C++ test; the job's budget did not. The row is checked outside
testmgr by ~/pxx-dupwt-helpers/cx17row.py (3 workers; 0 not SAME at
a0fe72c924), so C++ landings were not blind, but the full tier reports it red
every run and hides a real failure in that row.

Fix options (pick one, do not loosen silently):
- split the loop into testmgr jobs of ~100 tests each (the row already
  lists them; a generated split keeps one source of truth), or
- give testmgr the row as its own parallel job class, as cx17row.py does.
A larger timeout alone only moves the cliff.

## Fixed (4c7eb917f3, 2027-01-01)

The first option: the row is one list, CXX17_ROW in the Makefile, run
by tools/cxx17_row.sh as 9 testmgr jobs (slice k/9 each). Whatever stays
in the job named after parse_cases.cpp (parse_cases, the header parse) takes
0.06 s. Confirm it in the next full run (open-list B14).
