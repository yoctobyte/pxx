---
title: "a routine-local typed const of a dynamic array is refused"
status: done
owner: claude-pxx
area: pascal
---

## Problem (found 2026-12-08, claude-pxx)

`procedure P; const c: array of LongInt = (1, 2);` failed with
`expected '[' before 'of'`. In fpc 3.2.2 it is a STATIC writable variable: a
`SetLength(c, Length(c) + 1)` in one call is seen by the next.
bug-p-a-typed-const-of-an-inline-specialize-tarray-is-an-unknown-type fixed the
program/unit-level form and left this one.

## Fixed 2026-12-08 (claude-pxx)

- pasparser_decl.inc, ParseConstSection: a routine-local dyn-array typed
  const is allocated with AllocStaticLocal and its element list recorded on
  the GLOBAL pending-init path (kind 10, run once at program entry; the list
  is constant, so entry vs first call is not observable).
- symtab.inc, AllocDynArray: honours AllocStaticLocal as AllocVar and
  AllocArray already did. It recorded SymStaticLocal but kept a frame slot,
  so the entry initialiser stored through a stack address (SEGFAULT).

Test test_routine_local_typed_const_of_a_dynamic_array: inline, named, nil,
string elements, Byte, specialize TArray, growth across three calls;
.expected is fpc 3.2.2's. valgrind: clean.
