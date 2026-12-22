---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: `auto x {e}` with one element was never deduced (the plain statement too, not only an if/switch init-statement)
---

# bug: `if (auto t{f()}; t == 4)` leaves t an undeduced auto

A braced `auto` declaration in an if/switch init-statement is not deduced:
`invalid operands to `==` (auto, int)`. The same declaration as a plain
statement (`auto s{f()};`) works. Found while testing
cpp17/condition_functional_cast_is_not_a_declaration; not seen in a corpus
yet.

Repro:

    int f(){return 4;}
    int main() { if (auto t{f()}; t == 4) return 5; return 0; }

## Fixed (claude-dupwt, 2026-12-22)

Not only the init-statement: a plain `auto s {f ()};` was undeduced too.
CxsInit's auto arm unwrapped a parenthesized list (style 2) but not a
braced one (style 3). One braced element now gives the element's type
([dcl.type.auto.deduct], C++17); `auto x = {e}` still makes the
initializer_list. Row: cpp17/an_auto_with_one_braced_element_deduces_the_elements_type.
