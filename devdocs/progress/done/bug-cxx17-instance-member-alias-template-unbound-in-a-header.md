---
title: "C++17: std::function's _Handler<_Functor> stayed dependent when its constructor came from a header"
status: done
owner: claude-dupwt
created: 2026-12-12
area: cxx17-frontend
summary: "A lambda converted to std::function inside a member function in a header (cmake's cmArgumentParser.h) failed with 'a dependent name outside a template instantiation (at _M_not_empty_function)', std_function.h:449. The member alias template _Handler<_Functor> was expanded with no binding for the class's own parameters (_Res, _ArgTypes...). CxsResolveT now pushes the enclosing instance's bindings for such an alias and does not memoize that result. cmFileCommand, cmParseArgumentsCommand and CTest/cmCTestHandlerCommand compile now."
---

# Symptom

`/usr/include/c++/15/bits/std_function.h:449: C++: a dependent name outside
a template instantiation (at _M_not_empty_function)` in three cmake units.
The same code compiled when it was pasted into the main file, and failed
only when it came from an included header. That is why hand repros kept
passing. Test: `test/cpp17/instance_member_alias_template_in_a_header.cpp`
and its `.h` (g++ prints `1 0 4 1`).

# Cause

The failing body was `function<void(Instance&, string_view)>::function(F&&)`
instantiated for the lambda. Its `_My_handler` is `_Handler<_Functor>`, a
member alias template of the *pattern* class. Its expansion,
`_Function_handler<_Res(_ArgTypes...), _Functor>`, names the class's own
parameters. In this analysis order no template context was pushed
(CxtCtxN = 0), so CxtSubstType left `_Res(_ArgTypes...)` dependent. The
qualified name `_My_handler::_M_not_empty_function` then had a dependent
qualifier (q = -2).

# Fix

In `CxsResolveT`'s alias-template arm (compiler/cxx_sema.inc):

- When no context is pushed, the alias belongs to a class that is not an
  instance, and a function is being analysed, push
  `CxtPushEnclosing(CtDScope[CxsFn])`. That binds the instance's arguments
  around the substitution.
- The result then depends on the function being analysed, so it is not
  stored in `CxsResMemo`.

# Method

- Reduced cmArgumentParser.h with a validity check: a cut was kept only if
  g++ still accepted the code and pxx still failed.
- Debug prints at the q = -2 error showed the instance's own arguments
  were concrete while the handler's first argument was still
  `func(_ArgTypes...) -> _Res`.
