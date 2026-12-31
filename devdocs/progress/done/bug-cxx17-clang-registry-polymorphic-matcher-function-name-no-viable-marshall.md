# clang Registry.cpp: a function returning PolymorphicMatcher, passed by name, fits no makeMatcherAutoMarshall

Status: open (C++ lane). Found by the clang census (census 5), 2026-12-27.

## Symptom

`clang/lib/ASTMatchers/Dynamic/Registry.cpp:137` (REGISTER_MATCHER
(argumentCountIs), every AST_POLYMORPHIC_MATCHER_P matcher):

    note: arguments (func(ref(unsigned int const)) -> ...PolymorphicMatcher<...>, const char [16])
    note:   candidate template ... makeMatcherAutoMarshall(func(ArgType1) -> ReturnType*, llvm::StringRef)
    error: no viable function for a call to `makeMatcherAutoMarshall`

## What is known

- Explicit template arguments fail too
  (`makeMatcherAutoMarshall<decltype (argumentCountIs (0u)), unsigned const &> (...)`):
  not deduction, the function name's conversion to the parameter.
- `auto *fp = &::clang::ast_matchers::argumentCountIs;
  makeMatcherAutoMarshall (fp, "...")` compiles.
- A function of one's own declared in clang::ast_matchers returning the
  real `internal::PolymorphicMatcher<internal::matcher_argumentCountIs0Matcher,
  void (internal::TypeList<CallExpr>), unsigned>` fails the same; returning
  `internal::Matcher<CallExpr>` compiles. So the return type matters.
- Small models (own PolymorphicMatcher with a variadic template template
  parameter, the dynamic::internal namespace layout, qualified names)
  all compile and run right.
- Repro with the real headers (compile with Registry.cpp's flags:
  `SRC=registry-red5.cpp u1.py BIN clang/lib/ASTMatchers/Dynamic/Registry.cpp`):
  ~/.claude/projects/-home-neo-pxx/scripts/registry-red5.cpp.

## Next step

Compare the function type sema gives `::clang::ast_matchers::myf` (a
name) with `ReturnType (*) (ArgType1)` substituted, in CxoIcs's function
to pointer conversion (CxsSameFuncType): likely the real
PolymorphicMatcher's return type is a ctkSpecial on one side and the
instance class on the other.

## 2026-12-31: compiles

With claude/tempeh2 through the function-type key change (keyed by parts
in CxtTypeKeyS) the no-viable error is gone. The unit then needs more than
8 MB of stack (IRLowerAST, bug-irlowerast-stack-overflow-on-800-deep-
nested-calls, fixed by frank-user's raised stack limit): with `ulimit -s
65536` it compiles, rc 0.
