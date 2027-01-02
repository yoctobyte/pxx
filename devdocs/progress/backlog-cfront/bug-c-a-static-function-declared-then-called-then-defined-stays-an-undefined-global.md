---
slug: bug-c-a-static-function-declared-then-called-then-defined-stays-an-undefined-global
track: C
prio: 40
type: bug
status: backlog
created: 2027-01-02
owner: unassigned
summary: "In the 574 MB C of llvm OpenMPDecompositionTest.cpp, one static function that is declared, called and later defined comes out as an undefined global reference: the object would not link"
---

# A static function declared, called, then defined stays an undefined global

Found 2 Jan while checking llvm unittests/Frontend/OpenMPDecompositionTest.cpp,
which compiles since the OpenMP out-of-memory fix (done/bug-cxx17-llvm-
openmpdecompositiontest-runs-out-of-memory). Loud, not silent: the object
does not link ("undefined reference").

The C that the C++ front end writes (--dump-cpp) is right:

- line 43977: `static void <ctor>(union cx...Variadic_union... *this, struct cxSt16in_place_index_tILm25EE, struct cx...DetachT... *);`
- line 351027: the call
- line 351041: `static void <ctor>(... *this, struct cxSt16in_place_index_tILm25EE l731452_, ...) {`

The two signatures differ only in parameter names. `<ctor>` is
std::__detail::__variant::_Variadic_union<false, (77 tomp::clause types)>::
_Variadic_union<25, tomp::clause::DetachT<...>>(std::in_place_index_t<25>,
DetachT&&): a 1852-character mangled name, in the outermost union level.
The other union levels' constructors of the same shape (about 85) come out
local (`t`) as they should. In the object this one is `U`, with global
binding, so the call was bound to neither the prototype nor the
definition.

Not the identifier sharing of the C lexer (CLexIdFind, new the same day):
a build without it (and a 1 GB token pool) gives the same `U`.

Did not reproduce with:
- a std::variant of 30 structs constructed at index 25 (matches g++);
- plain C with four 2000-character static function names that differ
  only in their last three characters, prototype, call and definition
  in that order (matches gcc, no `U`).

Still to try: an empty struct passed by value (in_place_index_t) in a
static prototype plus a definition with a named parameter; the position
(line 351027 is in the last third of a 574 MB file, 112581 distinct
identifiers: a symbol-table or hash capacity); a reduced copy of the C
(the --dump-cpp text does not compile on its own: it lacks the runtime
declarations added after the dump, "too few arguments to function
_ZSt24__throw_out_of_range_fmtPKcz").

Files: /scratch/pxx-sdred-cxx/omp/dump2.c (the C), o.o and o3.o (objects, with and without
the sharing), g.o (g++'s object), extra.u (pxx's undefined symbols that
g++'s object does not mention). The flags are in /scratch/pxx-sdred-cxx/omp/cmd.txt.
