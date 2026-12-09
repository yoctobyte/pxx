---
title: "C++17: a class nested in a class template counted as non-dependent (gcc hash_map find_with_hash)"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: `hash_table<hash_entry> m_table` inside `hash_map<K, V>`

hash_map nests `struct hash_entry { ... typedef Key compare_type; }` and
holds a `hash_table<hash_entry>`. `CxtDependent` had no case for a class
type, so the pattern's hash_entry counted as non-dependent. As a result,
`hash_table<hash_entry>` was instantiated while parsing, over the
pattern's class, with `compare_type` still `Key`. In hash_map<int, ...>
the call `m_table.find_with_hash(k, ...)` then had no viable candidate
(a `K const&` parameter). This affected 21 gcc census files
(find_with_hash, find_slot_with_hash).

`CxtNestedInPattern`: a class nested at any depth in a class template's
pattern is dependent, so the member is substituted per instance (to the
instance's hash_entry). Instantiated classes are excluded: an instance
of a member template is scoped in the pattern but concrete
(`__uniq_ptr_impl::_Ptr<int, default_delete<int>>`, which unique_ptr
needs).

Test: `test/cpp17/nested_class_of_template_as_template_arg.cpp` in the
`--cxx17` row. ctfc.cc and ctfout.cc get past hash-map.h:191.
