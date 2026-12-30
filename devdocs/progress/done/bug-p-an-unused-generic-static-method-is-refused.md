---
prio: 45
type: bug
status: done
---
# Pascal: a class with an unused generic `static;` method was refused

`class function M<T>(a: T): T; static;` that nothing calls:
"expected ':' before ';'". The unused declaration was cut out up to its first
`;`, and `static;` was then read as a field. `inline;` and `overload;` too.
With two instances in use, only the last one kept its directives.

Fix: ExpandGenericMethodOf takes the directives along.
Test: test_an_unused_generic_static_method.

Not done: a generic method in a record (`TR = record class function Mk<T>`)
is still refused.
