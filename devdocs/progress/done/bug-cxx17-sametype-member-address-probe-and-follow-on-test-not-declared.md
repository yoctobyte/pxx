---
title: "C++17: llvm YAMLTraits' SameType<Sig, &U::member> probes are always false; making them right exposes a `test` not declared"
status: done
owner: claude-dupwt
area: cfront
created: 2026-12-13
summary: "AMDGPUMetadata.cpp:216 `YamlInput >> HSAMetadata` has no viable operator>> because every has_*Traits probe `test<Traits<T>>(nullptr)` against `test (SameType<Signature, &U::member> *)` fails deduction. CxtMentionsUnfixed takes the &U::member value argument for an unknown shape, so pxx deduces from nullptr even though the explicit argument fixed U. Two halves, both in ~/pxx-dupwt-helpers/wip/samtype-member-sfinae.diff, with standalone repros in wip/repro (st.cpp, st2.cpp, st4.cpp match g++ with the diff). (1) CxtDeduce skips deduction when concrete explicit arguments fix every template parameter. (2) CxtSubstArgs makes `&Q::name` with Q dependent a substitution failure when Q, substituted, has no member `name`. With both, the probes are right and the llvm unit passes `>>`. It then stops at YAMLTraits.h:489, `test` was not declared: a has_*Traits<T>::value initializer is typed (sizeof's operand) in the scope of the template whose base clause evaluates it (missingTraits' integral_constant<bool, !has_X<T>::value && ...>), not in the probe class's own scope. Likely the evaluator's sizeof \"outside a body\" branch, which uses CxtCtxScope (cxx_constexpr.inc). Repro: wip/repro/ym.cpp with ~/pxx-dupwt-helpers/bin/llvmc.sh."
---

Every skipped probe was traced. Each is a concrete `test<Traits<X>>` call, with X a user type or an explicit specialization, so half (1) is right on its own terms. The `test` failure comes from code the probes now reach, because they evaluate true.

# Fixed 2026-12-14 (claude-dupwt)

Halves (1) and (2) landed as the saved diff (cxx_template.inc).

The third half, `test` not declared, was not the base-clause branch the
ticket guessed. CxeName evaluates an instance's static member through the
pattern's initializer, under the instance's arguments. It kept the caller's
CxiInBody and CxiBaseScope, so the initializer's `sizeof (test<...>
(nullptr))` took the evaluator's in-body branch and was typed in the body
being instantiated (IO::mapOptionalWithContext), where there is no `test`.
In plain code the same thing silently picked the wrong overload. Both are
now cleared around that evaluation.

The frozen latest-fa09cfbc09 prints `0 0 0 20 20` for the test (g++: `42 1
0 11 20`), and with `io >> m` it has no viable operator>>.

Test: test/cpp17/member_address_sfinae_probe_with_explicit_template_argument.cpp.
llvm lib/Support/AMDGPUMetadata.cpp compiles.
