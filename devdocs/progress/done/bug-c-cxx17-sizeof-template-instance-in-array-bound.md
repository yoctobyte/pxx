---
title: "C++17: sizeof of a class template instance in a template's array bound (gcc vec.h `N`)"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: `unsigned char m_data[sizeof (T) * N]` with T a template-id

gcc's `auto_vec<T, N>` sizes its storage as `sizeof (T) * N`. Through
`vector_builder : auto_vec<T, 32>` with `T = poly_int64`
(`poly_int<1, long>`), the instance's bound is folded while it is cloned.
There `sizeof(T)` substitutes to a template-id (`ctkSpecial`) that has
not been instantiated, and `CxeSizeAlign` had no case for one. The bound
did not fold, and sema later met the pattern's `N` with nothing bound:
"`N` was not declared" (21 gcc census files), or "`N` is not a value".
Without the N factor, the size was 1.

`CxeSizeAlign` now sizes a non-dependent, non-alias template-id through
`CxtInstantiateClass`. (`CxtSpecialize` is the function-template path:
it returned an empty decl with no members.)

Two crashes that the 32 files then reached (found under `{$R+}`):
- `CxtArgsDependent` indexed an argument not yet deduced (-1) in a
  deduction's partial context. It now counts as dependent.
- `CxtInstantiateClass` indexed pattern -1 for a template that was only
  declared, never defined. Its instance is incomplete (-1).

Test: `test/cpp17/sizeof_template_instance_in_array_bound.cpp` in the
`--cxx17` row. Of the 33 census files stopped at vec.h `N`/`value`, 32
now get past it; ipa-inline-analysis.cc still stops there. rtl-error.cc
and analyzer/program-point.cc now get through the frontend and stop in
the C backend on vec.h's bitfield `m_using_auto_storage`.
