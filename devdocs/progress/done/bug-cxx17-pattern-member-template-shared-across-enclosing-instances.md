---
title: "C++17: a partial specialization's member class template was instantiated once for every enclosing instance"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-13. A member class template named in the pattern while the pattern's parameters are bound (std::function<R (Args...)>'s constructor constraint _Requires<_Callable<_Functor>>) was keyed by its own arguments only, and CxtInstantiateClass hid the enclosing binding (CxtCtxBase): every std::function shared the first _Callable<L>, so a lambda was viable for a std::function of any arity and overloads by arity were ambiguous (cmake cmArgumentParser::Bind (name, lambda)). The instance key now carries the bound enclosing arguments (exact parameter match, CxtBoundExact, not depth and index), and that binding is pushed while the instance is made. Test test/cpp17/std_function_overloads_by_callable_arity.cpp."
---
