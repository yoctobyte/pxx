# C++: a member class template of a partial specialization, named in a body, is the pattern's

Found by llvm census 4 (2026-12-27): MemProfTest, LoopPassManagerTest (and
PGOInstrumentationTest before other fixes) stop at googlemock's
gmock-actions.h:822,

    template <typename G>
    void Init(G&& g, ::std::false_type) {
      fun_ = IgnoreArgs<typename ::std::decay<G>::type>{::std::forward<G>(g)};
    }

inside `Action<R(Args...)>`, a partial specialization. In the instantiated
body, `IgnoreArgs<...>` is the partial specialization pattern's member
template, not the copy in the instance `Action<int(int, long)>`: its
`operator()` returns the pattern's `R`, so no `std::function<F>::operator=`
takes it ("no viable function for `operator=`"). With a non-template
`operator()` it gets through sema, and the mangled name shows the pattern
(`_ZNK6ActionIFT_DpT0_EE10IgnoreArgs...`).

Model: wip/ignoreargs-partial-spec-member-template.cpp in
~/.claude/projects/-home-neo-pxx/scripts (g++: 42).

Tried: CxtSubstType0's ctkSpecial arm maps a member template of a class
pattern to the enclosing instance's (CxtNestedInstance) only when
CxtNestedInPattern holds; adding `or CxtNestedInPartialSpec(i)` fixes the
model but breaks every std::visit: variant's
`_Multi_array<...>::__result_is_deduced` (`__untag_result<_Tp>`, a member
template of a partial specialization with partial specializations of its
own) became false, and __gen_vtable_impl took the __invoke_r branch.
Restricting it to bodies (CxiInBody > 0), or to member templates with no
same-named sibling templates, did not help std::visit either. Reverted.
