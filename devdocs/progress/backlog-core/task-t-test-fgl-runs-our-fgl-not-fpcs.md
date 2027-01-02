---
summary: "test-fgl says it compiles fpc's real fgl.pp, but under --mimic-fpc our own lib/rtl/fgl.pas comes first, so it tests ours"
type: task
prio: 25
track: T
status: open
---
# test-fgl runs our fgl, not fpc's

`--mimic-fpc` puts lib/rtl before every `-Fu` directory. Since we ship an `fgl`, tools/run_fgl_corpus.sh no longer
compiles fpc's. Give the runner a copy of fgl.pp under another unit name, or a flag that lets -Fu win, and correct the
banner. The seven drivers pass with ours.
