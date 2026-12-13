# bug: `if (auto t{f()}; t == 4)` leaves t an undeduced auto

A braced `auto` declaration in an if/switch init-statement is not deduced:
`invalid operands to `==` (auto, int)`. The same declaration as a plain
statement (`auto s{f()};`) works. Found while testing
cpp17/condition_functional_cast_is_not_a_declaration; not seen in a corpus
yet.

Repro:

    int f(){return 4;}
    int main() { if (auto t{f()}; t == 4) return 5; return 0; }
