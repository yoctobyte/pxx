# bug: llvm YAMLParser.cpp:731 `std::string (2 - HexStr.size (), '0')` -- no viable function for `basic_string`

In llvm::yaml::escape:

    std::string HexStr = utohexstr(*i);
    EscapedInput += "\\x" + std::string(2 - HexStr.size(), '0') + HexStr;

The full unit fails there ("no viable function for a call to
`basic_string` (at `std`)", on master 2871eccbf4 plus the queued batch).
Not reproduced in isolation:
- the same lines with <string> alone compile and run;
- with llvm/ADT/StringExtras.h and the function in namespace llvm::yaml they compile;
- with every #include of YAMLParser.cpp, then lines 1..241 or 1..576 of the file, then escape(): the line passes (a later, unrelated "encodeUTF8 not declared" from the cut);
- lines 1..702 plus escape(): a different first error, STLExtras.h:2156 "no viable function for a call to `adl_begin`".

So it depends on context after escape(), or on the order sema meets
things. Next step: an automatic reduction (each compile is about a
minute), or a sema trace of the candidate list at 731.

## Findings, 2026-12-13 (with frank's adl_begin fix applied)

- With frank's adl_begin fix applied, lines 1..702 plus escape() compile. A
  chunk reduction of lines 1..1112 keeps: the includes, the Scanner class
  (242-573), escape() (703-769) and Scanner::removeStaleSimpleKeyCandidates
  (1099-1112). Inside that function, the declaration
  `SmallVectorImpl<SimpleKey>::iterator i = SimpleKeys.begin();` alone is
  enough (`auto i = ...` is not). Reduced file:
  /data/tmp/testtmp/my3/yred/d.cpp (pxx2 tree plus frank's 2b9a10df49).
- Why 731 fails: the candidate list for basic_string lacks the
  (size_type, char, alloc) and (const char *, alloc) constructors. Both are
  templates guarded by _RequireAllocator<_Alloc>, and
  `__is_allocator<std::allocator<char>>` chooses the primary (false), because
  its partial specialization's
  `void_t<..., decltype(declval<_Alloc&>().allocate(size_t{}))>` does not
  match.
- In the failing file the choice is made about 9 instantiation contexts deep
  (CxtCtxN 15, CxtCtxBase 9, CxiBaseScope 392 set by an enclosing base-class
  substitution). In a standalone file it is made at depth 3, with
  CxiBaseScope -1, and matches.
- Clearing CxiBaseScope inside CxtChooseSpec routes the decltype through the
  partial-specialization branch of CxtSubstType0, but the match still fails:
  CxiDecltypeIsolated of `std::declval<_Alloc&>()` (its trailing
  `decltype(__declval<_Tp>(0))`, base scope std = 639) returns -1 there,
  where the standalone file gets `ref(std::allocator)`. So the deep context
  leaks into declval's decltype: probably a binding of `_Tp` or of the
  `__declval` overloads from an outer context on the stack (CxtCtxBase 9 means
  CxtBound may still see contexts 9..14).
- Next: trace CxiDecltypeIsolated / CxsDecltypeIn for `__declval<_Tp>(0)` at
  that depth: what `_Tp` binds to, and why the call has no viable function.

## Resolution, 2026-12-13

The node is std::declval's trailing decltype. An outer evaluation of
it (about seven contexts deep) was still active when the inner one,
for __is_allocator's `declval<_Alloc&>()`, asked for the same node.
CxiDecltypeIsolated's recursion guard keyed on the node alone, took
that for a decltype coming back to itself, and returned -1. The guard
now keys on the node and the innermost context's arguments. With that,
YAMLParser.cpp compiles. No standalone repro was found: shallow
nestings of declval in decltype bases do not reach that guard. The
check is the reduced file /data/tmp/testtmp/my3/yred/d.cpp, which now
gets past line 545.
