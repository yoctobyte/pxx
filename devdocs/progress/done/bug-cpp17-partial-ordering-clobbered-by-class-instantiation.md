---
slug: bug-cpp17-partial-ordering-clobbered-by-class-instantiation
track: C
prio: 5
type: bug
blocked-by: []
created: 2026-12-09
owner: pxx
summary: "C++17 workstream B: `a != b` on two std::vector<int>::iterator was ambiguous between libstdc++'s two __normal_iterator operator!= templates. Partial ordering set up its deduction slots, then substituted synthesized types into It<L, C>; instantiating __normal_iterator<S0, S1> instantiates iterator_traits<S0> through a member typedef, which picks among partial specializations by deduction and reused the same slots. CxtAtLeastAsSpecialized now substitutes first. Row cxx_template covers it."
status: done
---

# Partial ordering was clobbered by a class instantiation

frank-user reported (milestone 2, std::vector):

    #include <vector>
    int main() { std::vector<int> v; auto a = v.begin(); auto b = v.end(); return a != b; }

It failed with "ambiguous for `operator!=`" between `stl_iterator.h`'s `operator!=<_IteratorL, _IteratorR, _Container>` and `operator!=<_Iterator, _Container>`. The second template is more specialized.

A toy with the same two templates resolved fine. It broke once the class had `typedef tr<I> tt;` and `tr` had a partial specialization, as `__normal_iterator`'s `typedef std::iterator_traits<_Iterator> __traits_type;` does.

`CxtAtLeastAsSpecialized` set up template 2's deduction slots (`CxtDed*`) and then, per parameter, substituted template 1's synthesized arguments with `CxtSubstType`. That instantiates `It<S0, S1>`, its member typedef instantiates `tr<S0>`, and choosing among `tr`'s partial specializations runs deduction, which reinitialises the same global slots. Deduction then failed in both directions, so neither template was more specialized.

## Fix

All of template 1's parameter types are substituted before template 2's slots are set up.

## Test

Row `cxx_template`: `tr<I>` with `tr<I*>`, `It<I, C> { typedef tr<I> tt; I p; }`, and `ne` declared both as `<Lt, Rt, C>(const It<Lt,C>&, const It<Rt,C>&)` and as `<I, C>(const It<I,C>&, const It<I,C>&)`. `ne(ia, ib)` gives `_Z2neIPi2CnEiRK2ItIT_T0_ES7_`, as g++ does; the previous code says ambiguous.
