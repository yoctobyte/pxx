---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: `E::X` with E an enum member of a class template had the pattern's enum type, in an instance's body and in a derived class
---

The parser resolves a qualifier when it reads it. For `OptionValue::Val`,
with OptionValue an enum member of a class template, that is the
pattern's enum, both in a member's body and in a class derived from a
specialization. The enumerator then had the pattern's enum type, not the
instance's clone, and `run1 (OptionValue)` (the instance's) had no viable
candidate. llvm CommandLineTest's PrintOptionTestBase<F>::runTest with
cl::init (OptionValue::Val) failed in CommandLine.h, "no viable function
for a call to setInitialValue". A qualified `Base<10>::OptionValue::Val`
was right.

CxsName now looks such an enum's name up again from where it is used. If
that finds the instance's clone of exactly that enum, the clone's scope
is used: a scoped enum's own scope, or for an unscoped enum (whose clone
shares the pattern's scope) the instance class, where its enumerators
are.

Test: cpp17/enumerator_qualified_by_a_class_template_member_enum_has_the_instance_enum_type.
