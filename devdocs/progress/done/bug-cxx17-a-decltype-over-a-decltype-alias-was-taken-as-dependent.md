---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: `using iterator = decltype(std::declval<items_type>().begin());` with items_type a concrete decltype alias stayed `decltype(...)`: CxsNodeDependent took every decltype type (a cast's, a template argument's, a variable's) as dependent; nlohmann unit-json_view had invalid operands to `==` (7 json units)
---

# A decltype over a decltype alias was taken as dependent

    using items_type = decltype(std::declval<json_view>().items());
    using iterator = decltype(std::declval<items_type>().begin());
    iterator first, second;
    first == second;            // invalid operands (decltype(...), decltype(...))

CtIsDependent calls every ctkDecltype dependent, and CxsNodeDependent used
it for a cast's type, a qualifier's type, template arguments and the
types of named variables. CxsDecltypeOf then declined the outer
decltype. Now a decltype type (under cv, pointers and references) is
judged by its operand (CxsDepType), and template arguments argument by
argument (CxsArgsDep).

Row: cpp17/a_decltype_of_a_concrete_decltype_alias_is_concrete.
