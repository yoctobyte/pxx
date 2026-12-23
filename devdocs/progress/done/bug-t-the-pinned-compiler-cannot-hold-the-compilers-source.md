---
title: "The pinned compiler cannot build master: token char pool overflow"
status: done
area: tooling
created: 2026-12-23
prio: 95
---

`cp pinned compiler/pascal26; make compiler/pascal26` failed from 5a6750ede5 on.
Pin v456 has an 8 MB token text pool (raised to 64 MB in 3465425eaf, a day
after the pin), and the compiler's own source passed 8 MB. Work trees did not
notice: their compiler/pascal26 is newer than the pin.

The fixedpoint recipe now builds a compiler without seven front ends (SEED_SLIM)
when the seed fails that way, and builds the whole compiler with that one. The
result is byte-identical to a normal self-build. The next pin makes this path
unused; nothing else depends on it.

Check before landing a large change: a build from the pin, not only from the
work tree's own compiler.
