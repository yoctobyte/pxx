---
title: "C++17: `using parent::parent;` through an alias; inherited constructors convert implicitly"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: inheriting constructors named through an alias, and used for conversions

gcc rtl-ssa (member-fns.inl `return { m_first_use, nullptr };` building an
`iterator_range<use_iterator>`) failed with "no viable function for a call
to `iterator_range`". `use_iterator` is iterator-utils' `list_iterator`,
which inherits its constructors from `wrapper_iterator<T *>` with
`using parent = wrapper_iterator<T *>; using parent::parent;`.

Four gaps:

1. Parser: `using parent::parent;` with a dependent qualifier was not
   flagged as an inheriting-constructor declaration. It is flagged now when
   the name repeats the qualifier's last component (CpQualLastIs).
2. Sema (CxsInheritedCtors): such a using names the base through a
   typedef, so it is matched by the typedef's class, not by name.
3. Overload (CxoUser): implicit conversions took only the class's own
   converting constructors. Inherited ones (including constructor
   templates, from a non-class source only) now count too.
4. Sema (CxsConvertArg): when the chosen converting constructor is a base's
   constructor template specialization, the derived class's forwarding
   constructor is used (CxsInheritChosen). Before this it built a base
   object and then tried to copy that through the template.

Not covered yet: calls through a pointer to member function
(`(c->*Next) ()`, list_iterator::operator++). Member pointers are absent
from sema and emit.

Test: `test/cpp17/inherited_ctors_through_alias_and_conversion.cpp` in the
`--cxx17` row.
