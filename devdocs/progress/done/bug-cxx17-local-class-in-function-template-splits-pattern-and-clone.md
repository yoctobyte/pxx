---
title: "C++17: a local class of a function template is two classes in its instance (pattern and clone)"
status: done
owner: claude-dupwt
area: cfront
created: 2026-12-13
summary: "In an instantiated function template body, struct Arguments : PR { std::string V; } declared locally: Parser<Arguments> keeps the pattern's class while &Arguments::V is a member pointer to the clone (decltype (&Arguments::V) is not std::string Arguments::*). Repro in ~/pxx-dupwt-helpers/wip/repro/bc3.cpp and bc4.cpp (g++ 111, pxx 1 and 100); pre-existing (frozen latest-e92622e814 the same). cmake cmCMakeHostSystemInformationCommand.cxx:586 QueryWindowsRegistry's cmArgumentParser<Arguments>.Bind ("VALUE"_s, &Arguments::ValueName): the Bind template's enable_if_t<is_base_of<cT, Result>> fails (cT the clone, Result the pattern), so it is no viable function (was ambiguous before member-template defaults were checked). CxiLocalClass is not reached for these types (traced)."
---

# Fixed 2026-12-14 (claude-dupwt)

Two causes:

- CxtMentionsLocal (the check for whether a non-dependent type must still
  be substituted in an instantiated body) did not look into template-id
  type arguments or member pointers. So Parser<Arguments> kept the
  pattern's Arguments. It does now.
- A member pointer to a template-id member type: substitution kept
  `W<char> A::*` with W<char> as written, while decltype (&A::w) has the
  instance. The ctkMemPtr arm of CxtSubstType now instantiates a concrete,
  non-alias template-id member type. CxsResolveT gained a ctkMemPtr arm,
  and CxsResolvableArg takes such a member pointer, so the same holds
  outside templates.

Test: test/cpp17/member_pointer_into_a_local_class_of_a_function_template.cpp
(g++ `1111 111 5`). cmCMakeHostSystemInformationCommand.cxx compiles.
