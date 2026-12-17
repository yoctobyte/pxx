---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: a nested braced element holding a class-template prvalue missed the initializer_list constructor
---

SILENT in one shape. nlohmann json's `json x = {{"a", std::string (3, 'x')}};` built the array ["a","xxx"], not the object {"a":"xxx"}, and two such pairs were "no viable function for a call to basic_json" (unit-bson, unit-file_input, nlohmann census6). Each {key, value} is converted to json_ref<json>, the string through `template <class... Args, enable_if<is_constructible<json, Args...>>> json_ref (Args &&...)`. The elements of a nested braced list are not analysed when its conversions are ranked, and carry their type as written: std::string (3, 'x') was the closed specialization basic_string<char> not yet instantiated (ctkSpecial), so the constructor's std::string && did not bind it and json_ref's initializer_list constructor was not viable; basic_json (basic_json &&) of the inner list won. CxoElemType resolves such an element's closed specialization before its conversion (CxoListFitsCtor, CxoListIcs0). latest-caeb01cfcd printed [a,xxx,] for g++'s [[a,xxx,],] and failed the two-pair form.

Test: cpp17/nested_braced_element_with_a_class_template_prvalue_takes_the_initializer_list_constructor.
