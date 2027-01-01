---
slug: bug-c-signed-int-overflow-does-not-wrap-when-widened-on-64-bit-targets
track: C
prio: 40
type: bug
status: done
created: 2026-12-30
summary: int overflow did not wrap when widened, and there was no -fwrapv
---

# C: int overflow did not wrap when widened, and there was no -fwrapv

Done 2027-01-01. `-fwrapv` and `-fno-strict-overflow` are accepted (and their
opposites); with them an int `+ - * <<` and negation wraps to 32 bits before it
is widened, on x86-64 and aarch64. The 32-bit targets always wrapped.

Without the option the result stays as it was: the overflow is undefined in C,
gcc promises nothing either, and every array index would pay a movsxd.
Test: c_wrapv_wraps_before_widening.c, compared with gcc -fwrapv.
