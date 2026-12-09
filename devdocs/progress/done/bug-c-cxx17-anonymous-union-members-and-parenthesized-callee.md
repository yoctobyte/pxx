---
title: "--cxx17: anonymous union members were not class members; (n::f)(x) was not a call"
status: done
owner: claude-dupwt
track: C
area: c
---

## Problem (reported 2026-12-09 by claude-pxx, on std::string)

1. `struct t { union { char buf[4]; long cap; }; char *data() { return buf; } };`
   gave "`buf` was not declared". The anonymous union was parsed as a nested
   class, with no storage in t and no visibility of its members. This is
   libstdc++ basic_string's `_M_local_buf`.
2. `(n::mn)(a, b)` gave "the called expression is not a function": a
   parenthesized callee (a paren node) was not unwrapped. This is libstdc++
   basic_string.h:1186 `(std::min)(__diffmax, __allocmax)`.

## Fix

1. Anonymous unions:
   - the parser gives an anonymous union (or struct) member with no
     declarator an unnamed field `__anon_<decl>` of its type, which provides
     the storage and the Itanium layout;
   - CpLookupBases, on a miss in a class scope, descends into each anonymous
     class that owns such a field (CpAnonMemberField). `struct { int a; } s;`
     has none, so its members stay out;
   - CxsMakeMember routes access through the unnamed field (`s.buf` becomes
     `s.__anon_7.buf`, recursively for nested ones);
   - an unnamed class gets the C tag `cxd<decl>`: two in one scope mangled
     alike (`Ut_` is not numbered).
   claude-pxx mirrors the field in CxtCloneMembers for class templates.
2. CxsCall unwraps paren nodes around the callee.

## Test

test/cpp17/anon_union_paren_call.cpp is in the `--cxx17` row and equals g++
(master: "`buf` was not declared"). It covers an anonymous union, a named
anonymous struct member, a nested anonymous union, sizeof, and parenthesized
calls of a function template and a function.
