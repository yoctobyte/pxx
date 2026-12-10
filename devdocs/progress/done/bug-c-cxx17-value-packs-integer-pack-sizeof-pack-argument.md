---
title: "C++17: non-type packs never deduced, __integer_pack unsupported, sizeof...(T) template argument folded without context (e2e map)"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: value packs, `__integer_pack`, `sizeof...` arguments

e2e `map` failed at tuple:2874: std::pair's piecewise constructor
(`map::operator[]` emplaces with it) delegates to
`pair (tuple<A...> &, tuple<B...> &, _Index_tuple<I...>, _Index_tuple<J...>)`.
Three gaps sat under it:

1. **Non-type packs never deduced.** `CxtDeduceArgs` expanded only a type
   pack (`Ts...`) as the last P argument, so `g (ix<I...>)` against
   `ix<0, 1>` was "no viable function". It now also takes a value pack
   expansion. The deduced elements are args (`CxtPackValueArg`: the pack
   parameter's type, so the mangled name says `Lm0E`, not `L?0E`).
   `CxtDedFinish0`/`CxtDedResult` keep value-pack elements as they are.
   An explicit value pack (`g<5, 6> ()`) used to be refused ("a non-type
   pack argument given explicitly") and is now taken.
2. **`__integer_pack (N)...`** (gcc's builtin behind
   `std::make_index_sequence` and `_Build_index_tuple`) was never expanded,
   so every index sequence was empty. `CxtSubstArgs` now expands it to
   0 .. N-1 once N folds. Named outside a template,
   `_Build_index_tuple<3>::__type` still read the primary's typedef. A
   typedef whose template-id holds a value pack expansion is now the
   instance's to say (`CpHasValueExpansion`, in cxx_parse.inc).
3. **`sizeof... (T)` as a template argument** (`integral_constant<size_t,
   sizeof... (T)>`, the base of `std::tuple_size<tuple<T...>>`):
   `CxtClosedNode` called the node closed, because its pack is named only in
   CtNStr. It was folded with no context, `value` stayed an expression, and
   the C named a static that was never defined. A sizeof... node is no
   longer closed.

e2e map now matches g++ byte for byte (e2e: same 17, error 3).

Test: `test/cpp17/value_packs_and_integer_pack.cpp` in the `--cxx17` row.
