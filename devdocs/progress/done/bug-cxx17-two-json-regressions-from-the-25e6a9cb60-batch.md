---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: two json units that compiled before 25e6a9cb60 failed with "a dependent name outside a template instantiation": unit-brace-init-copy-semantics (an argument with no type specialized an instance's member template) and unit-custom-key-type-full (the member-alias typedef fix instantiated basic_json at parse time)
---

# Two json regressions from the 25e6a9cb60 batch

Both units compiled with 0025a19ad2 and failed with 25e6a9cb60.

## unit-brace-init-copy-semantics

    std::tuple<std::pair<std::string, int>> t{{"a", 1}};
    // note: in static bool std::tuple<_Elements>::__valid_args() [with _Up = ?]

The braced element deduces nothing, so `__valid_args<_UTypes...> ()` got a
type argument with no type. CxeScopeInstanceMember (dee7dfbfe8) now maps
the pattern's __valid_args to the instance's member template, which,
unlike the pattern's, specialized with it and analysed its body with _Up
unbound. CxeCallee now takes no callee when a type argument has no type.

Row: cpp17/a_braced_argument_that_deduces_nothing_specializes_no_member_template.

## unit-custom-key-type-full

7af7ebd83a resolved a typedef of a member alias template's specialization
in the parser, through CpAliasTargetHook. That instantiates the target at
parse time: custom_key_test.hpp's `json::with_object_t<...>` basic_json
was made before the declarations after it were seen, and its
convert_by_serializers met `JSONSerializer<other_object_t>::to_json`
unbound. Reverted. Instead CpParseTypeName defers a class nested in a
class template, named through an alias template's specialization, to sema
(CtTyDependent), as it already did for typedefs. The parser's alias test
is CpIsAliasTemplate. The existing row
cpp17/a_typedef_of_an_instances_member_alias_template_names_the_instances_nested_class
still passes, and unit-allocator still compiles.
