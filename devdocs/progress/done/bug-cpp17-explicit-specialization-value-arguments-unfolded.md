---
slug: bug-cpp17-explicit-specialization-value-arguments-unfolded
track: C
prio: 5
type: bug
blocked-by: []
created: 2026-12-09
owner: pxx
summary: "C++17 workstream B: template<> struct cond<true> matched cond<false>. CxtChooseSpec compared an explicit specialization's argument key built from raw CtAVal, and the parser's `true` is a literal node with CtAVal 0 until folded. So std::__conditional_t swapped its branches (frank-user: cond_t<true, int, double> gave double, cond_t<false, ...> int), breaking pair's operator=. Both sides are now folded (CxtFoldedArgs), and the matched specialization keeps folded arguments so its symbol names the value. Row cxx_partial_spec covers it."
status: done
---

# Explicit specialization value arguments were compared unfolded

frank-user's repro (libstdc++'s `std::__conditional_t` shape):

    template <bool> struct cond { template <class T, class F> using type = F; };
    template <> struct cond<true> { template <class T, class F> using type = T; };
    template <bool B, class T, class F> using cond_t = typename cond<B>::template type<T, F>;

`cond_t<true, int, double>` gave double and `cond_t<false, int, double>` gave int (printed as garbage). A smaller form: `cn<true>::v` and `cn<false>::v` printed `0 1`, where g++ prints `1 0`.

`CxtChooseSpec` finds an explicit specialization by comparing `CxtArgsKey` of the arguments. The template-id's arguments are folded (`CxtCompleteArgs`), but the specialization's `<true>` is a literal node whose `CtAVal` stays 0 until folded. So `cond<true>` was taken for `cond<false>`.

## Fix

`CxtFoldedArgs` flattens a list and folds its value arguments. Both sides of the comparison use it. A matched explicit specialization keeps its folded arguments, so its members mangle `Lb1E`, not `Lb0E`.

## Test

Row `cxx_partial_spec`: `template <bool B> struct Cb { static void id(int); }` and `template <> struct Cb<true> { static void id(); }`, with the `true` left as an unfolded literal node. `Cb<true>` gives `_ZN2CbILb1EE2idEv` and `Cb<false>` gives `_ZN2CbILb0EE2idEi`, as g++ does. End to end, `cn` prints `1 0`.
