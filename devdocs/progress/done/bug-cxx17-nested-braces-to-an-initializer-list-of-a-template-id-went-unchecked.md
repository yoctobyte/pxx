---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: CxoListIcs0 checked a nested braced element against initializer_list's E only when E was a ctkClass; E kept as a template-id (optional<int>) let {{1, 2, nullopt}} pick vector(initializer_list) of one optional
---

# Nested braces to an initializer_list of a template-id went unchecked

    std::vector<std::optional<int>> v = {{1, 2, std::nullopt}};

[over.match.list]: the initializer-list constructor is viable only if
every element converts to E. Here the one element, `{1, 2, nullopt}`,
makes no optional<int>, so the constructors are tried next with the
inner list as the argument, and v has three elements. compiler/
cxx_overload.inc CxoListIcs0 ran its nested-list check only for an E
of kind ctkClass. vector<optional<int>>'s initializer_list<E> held E
as the template-id optional<int> (ctkSpecial), so the check was skipped
and the list constructor chosen. "no viable function for a call to
optional" followed (nlohmann unit-conversions2:906).

Fix: E is resolved (CxsResolveT) when it is a non-dependent template-id.

Test: test/cpp17/nested_braces_in_a_vector_of_optional_take_the_elements_as_the_list.
