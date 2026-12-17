---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: through a typedef of a class template instance's member alias template (`using my_json = json::with_allocator_t<my_allocator>;`), a nested class was looked up in the target's primary pattern; my_json::json_value's constructors took the pattern's StringType and nlohmann unit-allocator had no viable json_value
---

# A typedef of a member alias template named the pattern's nested class

    template <class S, template <class> class Al> struct bj {
      template <template <class> class Al2> using with_alloc_t = bj<S, Al2>;
      struct jv { jv(const S &); };
    };
    using MJ = bj<std::wstring>::with_alloc_t<my_alloc>;
    MJ::jv(v);                  // no viable jv: candidates jv(const S&)
    std::is_same<MJ::jv, bj<std::wstring, my_alloc>::jv>   // 0

The parser's `name ::` path (cxx_parse.inc) took the typedef's scope from
CpInnerOf, the alias target's primary. A member alias template written as
the qualifier itself was already resolved through CpAliasTargetHook; a
typedef of one was not. CpTypedefOfMemberAlias recognises the typedef; an
instance's member alias is resolved to its target instance and its members
are looked up there, and an alias of a pattern's member defers to sema.

Row: cpp17/a_typedef_of_an_instances_member_alias_template_names_the_instances_nested_class.
