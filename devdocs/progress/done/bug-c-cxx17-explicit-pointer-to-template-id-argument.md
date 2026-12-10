---
title: "C++17: an explicit template argument that is a pointer to a template-id matched no argument (gcc hash_map::traverse)"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: traverse<vec<const T *> *, f> (&v)

gcc's `hash_map<K, V>::traverse<Arg, f> (Arg a)` is called with an explicit
`Arg = vec<const decl_warn_count *> *`. The parameter's type kept the
template-id as written (`ctkSpecial` under a pointer). `&decl_warnings_vec`
has a pointer to the instance class, so `CxoIcs` found no conversion:
"no viable function for a call to `traverse`" (ipa-devirt.cc:3908,
ipa-inline-transform.cc:304, var-tracking.cc:9608).

`CxtFindInstance` looks up an existing class instance by template and
argument key, never instantiating. `CxtExistingInstances` maps a pointer to
a closed template-id onto a pointer to that instance. `CxoIcs` applies it
to both source and target. `CxtSameTypeLoose` lets the pointer-to-function
check of `traverse`'s `f` use the same equivalence.

Pointees only: the same mapping by value and through references makes
`std::pair<std::pair<..>, ..>` constructible, which then never finishes
compiling. See backlog
bug-c-cxx17-template-id-class-argument-param-types-and-pair-of-pair.

ipa-devirt.cc, ipa-inline-transform.cc and var-tracking.cc compile.

Test: `test/cpp17/explicit_pointer_to_template_id_argument.cpp` in the
`--cxx17` row.
