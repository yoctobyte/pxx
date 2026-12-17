---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: `using TS::TS;` / `using std::string::string;` with the qualifier a namespace-scope typedef of the base inherited nothing; json unit-bson's huge_string_t (char*, size_t) had no viable constructor
---

# Inherited constructors through a typedef of the base were not inherited

    typedef TB<char> TS;
    struct E : TS { using TS::TS; };              // E e (buf, 3): no viable E
    struct hs : std::string { using std::string::string; };

The parser marks the using-declaration as inheriting constructors (its
name repeats the qualifier's last component). CxsInheritedCtors then
matched it to a base only by the base's own name, by a class type on
the using, or by a typedef looked up in the class's or the base's
scope. A namespace-scope typedef (TS, std::string) matched none of
these, so nothing was inherited. nlohmann unit-bson:
`string_t index_name (data, size)` with string_t = huge_string_t
failed at binary_writer.hpp:2495.

Fix:
- compiler/cxx_parse_decl.inc: such a using keeps its qualifier as its
  type (the dependent qualifier type, or else the class owning the
  scope the qualifier named).
- compiler/cxx_sema.inc CxsInheritedCtors: a constructor-using whose
  type resolves to the base, or to the base's pattern, inherits it.

Test: test/cpp17/inherited_constructors_named_through_a_typedef_of_the_base.
