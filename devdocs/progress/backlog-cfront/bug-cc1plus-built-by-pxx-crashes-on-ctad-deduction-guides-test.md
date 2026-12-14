---
title: "cc1plus built by pxx crashes compiling cpp17/class_template_argument_deduction_through_guides.cpp"
status: open
owner: claude-dupwt
created: 2026-12-14
area: cxx17-frontend
summary: "The only FAIL in the s9 gcc census (pxx 81417bd1e4), at every -O level. s9's cc1plus aborts with free(): invalid size; s8's (ef6ab71b2a) segfaults at 38:22. The g++-built cc1plus is fine, so it is a miscompile in pxx's gcc build that predates s8."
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
