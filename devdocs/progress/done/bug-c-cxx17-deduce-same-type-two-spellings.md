---
title: "C++17: deduction conflict between a specialization and its instance"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: one type, two spellings, a false deduction conflict

gcc's c-family/c-common.cc failed at `vec_safe_push (tree_vector_cache, vec);`
with "no viable function for a call to `vec_safe_push`".

`tree_vector_cache` is `vec<tree_gc_vec, va_gc> *`, with
`typedef vec<tree, va_gc> *tree_gc_vec`. Deducing `T` of
`vec_safe_push (vec<T, A, vl_embed> *&, const T &)`:

- from the first argument, T is the class instance's recorded argument: the
  written `vec<tree, va_gc> *`, a pointer to a specialization not yet
  instantiated (ctkSpecial);
- from the second argument, T is a pointer to the instance itself.

CxtBindType compared the two by type identity, so they conflicted.

Fix: when two deductions for a slot differ, CxtBindType compares them after
resolving non-dependent specializations. It uses a new hook,
CxtResolveHook, which the driver sets to CxsResolveT beside CxtDecltypeOf.
Equal resolved types bind the resolved one. Resolving runs only on a would-be
conflict, so ordinary deduction is unchanged.

It fails only when the element type is itself a pointer to a `vec`
specialization; `vec<int, va_gc>` and `vec<tree *, va_gc>` deduced fine.

Test: `test/cpp17/deduce_same_type_two_spellings.cpp`, `--cxx17` row.
