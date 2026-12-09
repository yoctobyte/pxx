---
title: "C++17: parse-time specialization choice regressed gcc's tree.h (enumerator arguments)"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: tree.h:6679 "expected a parameter type (at `extended`)"

Reported by pxx2: a regression from edd5ebad73 (mine). Every gcc file
that includes tree.h stopped at its wide-int `ints_for` out-of-line
members, about two thirds of the 190 files that compiled on f3d06429e8.

Cause: edd5ebad73 made `CpMatchSpec` treat more than one fitting partial
specialization as ambiguous, but value arguments were compared only as
int or bool literals. gcc's `wi::ints_for<gw<extended_tree<N>>,
wi::INL_CONST_PRECISION>` fitted the INL_CONST_PRECISION,
CONST_PRECISION and `<T, VAR_PRECISION>` specializations alike. With the
dependent N nothing could decide, so the qualifier fell back to the
primary, which has no `extended`. The old first-fit rule had happened to
pick the right one.

Fix (`CpLitArgFits`, `CpMatchSpec`):
- Two enumerators fit only when they are the same one.
- A pattern written unqualified inside its namespace isn't found from
  the use site, so an enumerator against such a plain name is compared
  by spelling.
- An explicit specialization (`template<>`) that fits is chosen outright.

Checked on gcc 15.2: 21 of 24 sampled files that were `ok` in census5
are `ok` again. The other 3 are generated files outside the source
tree, which the sample didn't reach.

Not fixed, and already failing on f3d06429e8: sema chooses the primary
for a call through these specializations. Calling
`wi::ints_for<..., wi::INL_CONST_PRECISION>::zero(g)` picks the
primary's `int zero`.

Test: `test/cpp17/spec_enum_args_out_of_line.cpp` in the `--cxx17` row.
