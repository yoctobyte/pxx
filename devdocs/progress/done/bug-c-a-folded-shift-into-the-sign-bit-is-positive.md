---
prio: 50
type: bug
status: done
---
# C: at -O2 a folded shift into the sign bit was positive

`unsigned short v = 84; ... 11 > v << 25` was 0 at -O2 and -O3 (gcc: 1), and
`long long s += v << 24` added a positive number. The constant folder took the
sign from the operand's type; the code generators were fixed on the same day
(bug-c-a-shifted-byte-compares-as-unsigned-on-64-bit-targets). It now uses the
same ShlWrapsSigned.

Found by tools/c_random_programs.py (program 1011000).
Test: c_a_constant_shifted_into_the_sign_bit, six targets at -O0/-O2/-O3 by hand.
