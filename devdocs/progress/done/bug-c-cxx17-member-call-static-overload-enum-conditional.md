---
title: "C++17: p->f() with a later static overload; an enum conditional was promoted to int (silent with an int overload)"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: gcc's noninterposable_alias () and GET_MODE_ALIGNMENT (TYPE_MODE (t))

1. **Member call, static overload declared later.** symtab_node has
   `symtab_node *noninterposable_alias (void)` and then `static bool
   noninterposable_alias (symtab_node *, void *)`. For `p->f (...)`
   `CxsCall` passed the object to overload resolution only when the
   name found first (the last declared) was non-static. Every non-static
   candidate was then not viable: "no viable function for a call to
   noninterposable_alias" (ipa-profile.cc). The object now always goes in,
   and a static candidate ignores it, as before.
2. **Enum conditional (silent).** `c ? e1 : e2` with two prvalues of one
   enum type went through the usual arithmetic conversions and became
   `int`. By [expr.cond]/7 the same type is the result's type. gcc's
   `TYPE_MODE (t)` is such a conditional: passing it to
   `get_mode_alignment (machine_mode)` gave "no viable function"
   (ipa-param-manipulation.cc). With an `int` overload beside it, the
   wrong function was called silently.

Test: `test/cpp17/member_call_static_overload_and_enum_conditional.cpp`
in the `--cxx17` row.
