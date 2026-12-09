---
slug: bug-cpp17-invoke-result-pack-forwarding
track: C
prio: 5
type: bug
blocked-by: []
created: 2026-12-09
owner: pxx
summary: std::is_invocable / invoke_result were false: a type pack forwarded as an expression-style expansion (_S_test<_Functor, _ArgTypes...>) and declval<_Args>()... never expanded
status: done
---

# invoke_result

CxtSubstArgs expands `A...` stored as an expression pack expansion when A
names a type parameter pack (CxtTypeParamNamed), and CxiNodePackLen looks
into a name's explicit template arguments (declval<_Args>()...). A failed
overload resolution inside a SFINAE probe no longer runs on with -1
(CxsResolveOrDie callers exit).

Still open: is_invocable_r, std::__is_nothrow_invocable.

Row: cpp17/template_invoke_result.
