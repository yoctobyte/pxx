# testmgr: test-quick#03 (the argv0 canary job) ends red with no failing line when seven is loaded

Three times on seven, each with nothing else red:
- 2027-01-01, my rebase of a0fe72c924 on 0e868aa442 (the same commit alone: green);
- 2027-01-01, pxx2's rec cherry-pick;
- 2027-01-02, pxx2's 4a8db5fc77, at load 66.7 on 24 threads (pxx2's defconfig build plus other jobs).

The log shows qc_argv0_a26 and qc_argv0_b26 compiled "ok", then nothing: no
`cmp` "differ" line and no later step. On plexus, the compiler and its
/tmp copy give identical bytes for both the Pascal and the C canary.

The job is not only the canary. split_jobs keeps the copy, both canaries and
the smoke rows after them (dynarray torture, insert/delete, frozen strings,
...) as one group, because they share qc_argv0_copy26 or follow it without a
compile line. So the most likely cause is the job's time budget at high
load, reported as a plain red with no step named, not a byte difference.

To do:
1. Get the testmgr status and reason for the job from a red report
   (timeout or fail, step_i) before changing anything.
2. If it is a timeout: make it visible (the report should say TIMEOUT and
   the step), and split the smoke rows away from the canary so the job is
   small; not a bigger budget alone.
3. If it is a real fail, the canary has found a load-dependent difference:
   keep the binaries and diff them.

Workaround until then: re-gate when seven is quieter, and land only on a
green (pxx2, 2 Jan).

## 2027-01-02: what survives a red on seven

For 4a8db5fc77 (seven job 20270102-014358-9217) the job's out/ is empty;
/tmp/pxx-gate-7, the testmgr tmp dir and /srv/seven-scratch/<job> were
swept. Only the job log is left: "FAIL testmgr --tier quick (1278s)", the
recipe from the cmp on, and the tail of test-quick#03.log (qc_c26, a26, b26
each "ok:", then nothing; no "differ" line, which fits a timeout). So the
status/step_i that step 1 needs is not there.

Also to do (pxx2's suggestion): tools/gate.sh copies testmgr's report.json
(and the red job logs) into the seven job's out/ on a RED, so the verdict
survives the sweep.
