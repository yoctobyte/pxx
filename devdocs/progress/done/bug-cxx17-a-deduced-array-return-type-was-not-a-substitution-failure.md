---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: a function template whose return type substituted to an array or a function type stayed a candidate; [temp.deduct]/11 makes it a deduction failure (json value("k", "bar") picked the const ValueType& overload with char[4])
---

# A deduced array return type was not a substitution failure

    template <class V> V pick (const char *, const V &d);
    template <class V> std::string pick (const char *, V &&d);
    pick ("k", "bar");     // V = char[4] in the first: returns an array

g++ drops the first candidate. pxx kept it, chose it, and instantiated
the body. In nlohmann/json, `j.value ("string", "bar")` reached
`get_impl<char[4]>`, where no from_json was viable
(json.hpp:3324; unit-element_access2, unit-json_patch).

Fix: compiler/cxx_template.inc CxtSubstType, ctkFunc arm. A dependent
return type that substitutes to an array or a function type sets
CxtSubstFailed.

Test: test/cpp17/a_deduced_array_return_type_is_a_substitution_failure.
