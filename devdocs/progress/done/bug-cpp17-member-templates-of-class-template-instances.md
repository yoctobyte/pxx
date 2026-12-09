---
slug: bug-cpp17-member-templates-of-class-template-instances
track: C
prio: 5
type: bug
blocked-by: []
created: 2026-12-09
owner: pxx
summary: "C++17 workstream B: typename Q::template rebind<T>::other (std::allocator_traits, __alloc_traits) did not resolve. A class template instance clones its member templates with CtDPattern = the member template. CxtInstantiateClass then used that template decl as the class pattern, and never pushed the enclosing instance's arguments; CxtAliasOf missed member alias templates the same way. The lookup failed, and CxtMemberType returned the original type, with its template arguments unsubstituted. Found by frank-user on std::vector<int>::iterator. Row cxx_instantiate covers it."
status: done
---

# Member templates of class template instances

Reported by frank-user (workstream A) on the milestone-2 path:

    #include <vector>
    int main() { std::vector<int>::iterator i; return i.base() != 0; }

failed with "member access on a non-class (typename std::vector<...>::iterator)". `vector<int>::iterator` is `__normal_iterator<pointer, vector>`, `pointer` is `_Vector_base`'s, which is `__alloc_traits<_Tp_alloc_type>::pointer`, and `_Tp_alloc_type` is `typename __alloc_traits<_Alloc>::template rebind<_Tp>::other`. The `rebind<_Tp>` step kept `_Tp` raw.

## Cause

`CxtInstantiateClass` clones a member template `m` of the pattern as `nm` with `CtDPattern[nm] = m`, the member template, as `CxtSpecialize` expects. Instantiating `nm` itself (`rebind<int>` of `__alloc_traits<allocator<int>>`) took `CtDPattern[nm]` as the class pattern, which is a template decl, so the new class had no members. It also never pushed the enclosing instance's arguments, which a member template's members may name. `CxtAliasOf` did not look through the clone either, so a member alias template was instantiated as a class.

When the lookup of `other` failed, `CxtMemberType` returned the type it was given, with `_Tp` still in it.

## Fix

- `CxtInstantiateClass` looks through a member-template clone to its class pattern, and pushes `CxtPushEnclosing(CtDScope[tmpl])` around the members and bases.
- `CxtAliasOf` looks through the clone. Substituting an alias template, in `CxtSubstType` and in `CxtMemberType`, pushes the enclosing instance's contexts too.
- On a failure, `CxtMemberType` returns `typename Q::name<args>` with Q and the arguments substituted.

## Test

Row `cxx_instantiate`: `traits<A>` declares `template<class U> struct rebind { typedef U *other; typedef A outer; }` and `template<class U> using ref = U &`. In `VB<int, char>`, `typename traits<A>::template rebind<T>::other` is `int*`. `...::outer` is `char`, from the enclosing instance. `typename traits<A>::template ref<T>` is `int&`. Built with fpc and pxx; the other template and ABI rows are unchanged.
