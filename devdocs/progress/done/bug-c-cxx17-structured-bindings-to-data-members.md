---
title: "C++17: structured bindings to a class's data members"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

Only the `auto [a, b]` declarator was parsed (a variable named `[a,b]`); the
names were never declared, so libstdc++'s map::emplace, `auto&& [__a, __v]
= pair<_Args&...>(__args...)`, failed with "`__a` was not declared" (gcc
cc1plus cp/mapper-resolver.cc, reported by pxx).

CpDeclareBindings declares each name as `auto&& name = [a,b].#sb<i>`;
CxsMember resolves #sb<i> to the i-th non-static data member (of the first
base that has any, when the class has none): aggregates and std::pair.
The whole object is a local `l<N>_sb`, or a static `cxsb<N>` at namespace
scope. Not done: std::tuple / user tuple-like (tuple_size, get), arrays,
decltype of a binding (the reference type). Those report "a structured
binding of this type is not supported".
Test: cpp17/structured_binding_aggregate_and_pair.
