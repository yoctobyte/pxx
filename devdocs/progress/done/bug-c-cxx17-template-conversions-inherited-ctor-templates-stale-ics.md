---
title: "C++17: conversion function templates, __is_convertible on instances, inherited constructor templates; overload resolution wrote through a stale array reference"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: template conversions (gcc hash_map, text-art, unique_ptr<D> to unique_ptr<B>)

1. **Conversion function templates were never offered.** `template
   <typename K, typename V> operator std::pair<K, V> () const` (hash_map's
   iterator reference_pair; ipa-icf.cc `to_split.safe_push (*i)`). They
   are now deduced from the target type ([temp.deduct.conv],
   `CxtDeduceConv`) and compete as their specialization.
2. **`__is_convertible` on class template instances was always false.**
   The trait's operands arrived as unresolved template-ids, so no
   constructor was ever looked at, and `is_convertible<default_delete<TW>,
   default_delete<W>>` failed unique_ptr's converting-constructor
   constraint. The operands are now resolved, and both classes' member
   types are prepared before CxoUser looks at their constructors and
   conversion functions.
3. **Inherited constructor templates were dropped.** `using Base::Base`
   inherited only non-template constructors. libstdc++'s
   `__uniq_ptr_data` inherits `template<typename _Del> __uniq_ptr_impl
   (pointer, _Del &&)`, so `unique_ptr<B> b (std::move (d))` failed
   ("no viable function for a call to __uniq_ptr_data"). A base's
   constructor templates now join the constructor set. The specialization
   chosen gets its forwarding constructor in the derived class
   (`CxsInheritChosen`, built by the code the non-template case uses,
   now `CxsMakeInherited`).
4. **Stale reference into CxoCandIcs (memory safety).** `CxoRow` passed
   `CxoCandIcs[k]` as a `var` parameter to `CxoIcs`. When computing the
   conversion resolved overloads again (here a constructor template's
   `_Require<is_convertible<...>>`), the nested resolution saved and
   restored `CxoCandIcs`, reallocating it. The outer result was then
   written into freed memory and the row read "not viable":
   `add (std::unique_ptr<W>)` called with a `unique_ptr<TW>` had no
   viable function, although its conversion had been found. Each
   conversion is now computed into a local and stored afterwards. This
   could also have made other overload results depend on heap reuse.

5. **`template <>` opened a template depth level.** A member template
   of an explicit specialization (`template <> struct int_traits
   <wide_int_storage>`) then had its parameters one level deeper than its
   out-of-line definition, written without `template <>`, gave them. The
   definition never matched its declaration ("get_binary_precision has
   no definition to instantiate"), and was analysed as a plain function
   with its parameters unsubstituted. `template <>` now opens no level,
   since nothing in it is dependent.

Test: `test/cpp17/template_conversions_and_inherited_ctor_templates.cpp`
in the `--cxx17` row.
