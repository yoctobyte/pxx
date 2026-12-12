# bug: std::hash<std::string> picks the primary template (no operator())

Status: done

cmake's census: 61 units stopped at type_traits:3250 "the called object has
no operator()", 6 more in hashtable_policy.h, 3 at `__hash_not_enabled`.
All were std::unordered_map<std::string, ...>: libstdc++ 15's

    template<typename _Alloc>
      struct hash<basic_string<char, char_traits<char>, _Alloc>> : __str_hash_base<char, _Alloc> {};

did not match std::string. In CxtDeduceArgs a template argument of P with
nothing to deduce (char_traits<char>, a closed template-id as written) was
compared to A's (the instance char_traits<char>) by type index. It now uses
CxtSameTypeLoose, which counts a closed template-id as its existing instance.

An old frozen compiler (master-a7c7ff69b7) matched; when it regressed was not
bisected.

Test: test/cpp17/partial_spec_pattern_with_nested_template_id.cpp.
