---
title: "C++17: jsoncpp json_value.cpp: copying std::map<CZString, Value> finds no viable _S_select_on_copy"
status: done
owner: claude-pxx
area: cxx17-templates
created: 2026-12-12
summary: "FIXED 2026-12-13: two ways a member class template kept its pattern's dependent base. CxtNestedInstance found an instance of _Rb_tree_impl the enclosing _Rb_tree instance's scope holds under the same name, not the member template, and fell back to the pattern; and CxtDependent called a member class template's specialization with concrete arguments (impl<int> in tree<V>) not dependent, so it was instantiated while the pattern was parsed. Not alias-related: std::vector<std::string *> before the map copy is enough."
---

Source: /data/tmp/testtmp/dupwt/repos/cmake/Utilities/cmjsoncpp/src/lib_json/json_value.cpp
(flags as in done/bug-cxx17-cmake-jsoncpp-json-value-substitution-runaway.md).

Partial reduction: json_value.cpp's first 49 lines, a static
JSON_ASSERT_MESSAGE use (OStringStream), then dupPayload's
`value_.map_ = new ObjectValues(*other.value_.map_);`. Without the
OStringStream use, the map copy compiles.

## Fix (2026-12-13)

Reduced (no alias needed): a `class Value` holding `std::map<Key, Value>`
with a copy constructor and `operator[]`, plus a `std::vector<std::string *>`
anywhere. The debug print showed _Rb_tree_impl's bases still
`typename __alloc_traits<...>::rebind::other` and `_Node_traits<...>::_Header_t`.

1. CxtNestedInstance (cxx_template.inc) looks the member up in the
   enclosing instance's scope; once an instance _Rb_tree_impl<...> was
   declared there under the same name it shadowed the member template, the
   kind check returned -1, and CxtSubstType kept the pattern's template.
   Now an instantiated class whose pattern is a template stands for that
   template (as CxtMemberType already did).
2. CxtDependent: a specialization of a member class template of a pattern
   is dependent even with concrete arguments (not a member alias template:
   tuple's _ImplicitCtor<...> constraints are evaluated as written).

Test: cpp17/member_template_base_from_enclosing_instance.

json_value.cpp now gets to the C backend and stops at
`__builtin_fpclassify` (backlog-cfront/bug-cxx17-builtin-isfinite-fpclassify-undeclared.md);
json_reader.cpp at `String doc(std::istreambuf_iterator<char>(is), {});`
(backlog-cfront/bug-cxx17-direct-init-with-braced-argument-parsed-as-declaration.md).
