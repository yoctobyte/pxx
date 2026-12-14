---
title: "cc1plus built by pxx crashes compiling cpp17/class_template_argument_deduction_through_guides.cpp"
status: done
owner: claude-dupwt
created: 2026-12-14
area: cxx17-frontend
summary: "FIXED 2026-12-14: a condition declaring a reference tested its address (CxgCondText); gcc deduction_guides_for read an empty cache slot. Was: the only FAIL in the s9 gcc census (pxx 81417bd1e4), at every -O level. s9's cc1plus aborts with free(): invalid size; s8's (ef6ab71b2a) segfaults at 38:22. The g++-built cc1plus is fine, so it is a miscompile in pxx's gcc build that predates s8."
---

# Census

`/data/tmp/testtmp/dupwt/olv/s9.txt` (cc1plus built and linked entirely by
pxx at 81417bd1e4, compared with `link-gxx`), at each of the six -O levels:
435 SAME, 2 NOREF (as in s8), 1 FAIL, 0 DIFF.

# Repro

    cd test; g++ -B/data/tmp/testtmp/cc1plus/link-s9/ -std=gnu++17 -w -O0 -fno-pie \
      -isystem /usr/include/c++/15 -isystem /usr/include/x86_64-linux-gnu/c++/15 \
      -isystem /usr/include/c++/15/backward -isystem /usr/lib/gcc/x86_64-linux-gnu/15/include \
      -S cpp17/class_template_argument_deduction_through_guides.cpp -o /dev/null

s9 prints `free(): invalid size`. With `-B.../link-s8/`, the result is
`internal compiler error: Segmentation fault` at line 38:22 in `main`. The
test was added (2df9e27c5f) after the s8 run, so s8's census never ran it.

# Next

Find the gcc object involved: link a cc1plus from the g++-built objects plus
one pxx-built cp/ object at a time (the method from link-s7). The CTAD code
is in cp/pt.cc, deduction guides in cp/pt.cc and cp/call.cc.

# 2026-12-14: the first bisects were not fair

- Object bisect (olbisect.py, g++ objects as the good set, s9's as the bad
  set): `expr_cc.o` alone crashes an otherwise g++-built cc1plus. A function
  bisect over gcc's own compile of pxx's emitted C (fnb.py) points at
  `emit_move_insn_1`, which calls a null `insn_data[code].genfun`.
- The cause there is a layout mismatch, not a miscompile. pxx predefines
  `__GNUC__` 2 and `__GNUC_MINOR__` 7 in C++ mode too (`cpreproc.inc`), so
  gcc's sources see `GCC_VERSION` 2007, while g++ 15 sees 15002. Under
  `#if HAVE_DESIGNATED_UNION_INITIALIZERS`, i.e. `GCC_VERSION >= 4007` in
  C++, `insn_data_d.output` is a union (8 bytes) for g++ but a struct (24
  bytes) for pxx. So every later field, `genfun` included, is 16 bytes off
  between a pxx object and g++'s insn-output.o.
- An all-pxx cc1plus is consistent, so this is not the real crash. Mixing pxx
  and g++ gcc objects is only fair if the g++ side is built with
  `-DGCC_VERSION=2007` (ansidecl.h only defines it when unset).
- Also pxx's object calls its own global functions directly, so weakening one
  of them does not stop pxx's copy running. Bisect functions on gcc's compile
  of pxx's C (`--dump-cpp`; delete its `extern ... memcpy (void *, void *,
  ...)`), not on pxx's object.

Next: g++ objects with GCC_VERSION=2007 (`$T/gxx2007`, `$T/gxxcp2007`), a
link check, then olbisect against them
(`/data/tmp/testtmp/cc1plus/olb-ctad/g2007.sh`).

# 2026-12-14: found and fixed

A fair object bisect (g++ objects built with `-DGCC_VERSION=2007`) points at
`cp/pt.cc`. A function bisect over gcc's compile of pxx's C points at
`tsubst_expr`, and gdb on that `-g` build puts the crash in the static
`deduction_guides_for`:

    if (tree_pair_p &r = hash_map_safe_get_or_insert<hm_ggc> (dguide_cache, tmpl))
      { cache = r; if (cache->purpose == guides) ...

pxx emits the reference `r` as a C pointer, `struct cx11tree_pair_s **`, and
the condition tested `r`, the slot's address, which is never null. So a fresh,
empty slot counted as filled and `cache->purpose` read through null.

Fix: `CxgCondText` (compiler/cxx_emit.inc) dereferences a declared
reference: `(*r)`.

Verified: cp/pt.cc compiled by the fixed pxx and linked into s9's all-pxx
cc1plus compiles the CTAD test at -O0 and -O2, with assembly identical to the
g++-built cc1plus. Test:
`test/cpp17/condition_declaring_a_reference_tests_the_referenced_value.cpp`.
