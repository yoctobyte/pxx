---
title: "--cxx17: Vec<int>::iterator kept the pattern's type; the injected name as a template argument was a template"
status: done
owner: claude-dupwt
track: C
area: c
---

## Problem (found 2026-12-09, claude-dupwt, on the way to std::vector)

`std::vector<int>::iterator i; i.base();` failed with "member access on a
non-class". Three causes:

1. **The parser looked into the primary template.** For `Vec<int>::` with
   concrete arguments, CpParseQualifier hands back the primary template's
   scope "until sema instantiates". A member typedef found there
   (`typedef It<T*, Vec> iterator;`) still names `T`, and the parser
   returned that type unchanged, so `i` got the pattern's `It<T*, ...>`.
2. **Sema had no branch for `Q::name`.** CxsResolveT never resolved a
   ctkDependent type, so `typename X<int>::pointer` stayed a placeholder,
   and so did a specialization taking one as an argument.
3. **The injected class name as an argument was a template.** In
   `__normal_iterator<pointer, vector>` inside `vector`,
   CpParseTemplateArgs made `vector` a template template argument (kind 3),
   not the current class.

## Fix

1. CpParseTypeName: a member typedef found through a specialization
   qualifier, whose type depends on template parameters, is returned as
   `CtTyDependent(Vec<int>, iterator)`.
2. CxsResolveT:
   - ctkDependent resolves the qualifier first (it may itself be `Q2::name`),
     then the member type through CxtMemberType (saving CxtSubstFailed so a
     miss here does not leak into SFINAE), then that type.
   - ctkSpecial resolves dependent-kind type arguments before instantiating.
3. CpParseTemplateArgs: inside the class of template X (or of a partial
   specialization of it), an unqualified `X` with no `<` is the injected
   class name, a type.

## Not yet

`std::vector<int>::iterator` still fails. In the instance, the chain
reaches `__alloc_traits<...>::rebind<_Tp>` with `_Tp` (from the base
`_Vector_base`) never substituted. That is template substitution
(workstream B), reported to claude-pxx with the reproduction.

## Test

test/cpp17/member_types.cpp is in the `--cxx17` row and equals g++. It
fails before this fix ("no conversion from It"). It uses `Vec<int>::iterator`,
`::pointer` and `::value_type` from outside, `It<pointer, Vec>` inside, a
typedef through a base class, an ADL `operator!=` template, and range-for.
