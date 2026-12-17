---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: a member array bound folded after instantiation was one node for several instances; each took the size of whichever was evaluated last
---

# Instances of a class template shared one deferred array bound

CxtArrayBound substitutes a bound that cannot fold yet
(`char buffer[std::max ({sizeof (Ts)...})]`) as a cloned expression for
sema to evaluate later. Outside a body being cloned, CxiNode used the clone
maps the last body clone had left. U<char, Big> and U<short> got the same
node, so both took the size evaluated under whichever arguments were bound
at the time. Reported by pxx2 on llvm's json::Value storage (buffer 40 where
g++ has 32).

Fix: compiler/cxx_template.inc. A new helper, CxiNodeFresh, clones with
maps of its own, and CxtArrayBound uses it when CxiInBody = 0.

Test: test/cpp17/deferred_member_array_bound_is_per_instance. The published
compiler prints 8 2 40 2 2; g++ prints 12 8 40 2 4.
