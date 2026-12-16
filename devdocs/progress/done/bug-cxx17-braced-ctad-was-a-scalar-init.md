---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: a braced CTAD expression T{...} (std::pair{1, 2.5}) was "a scalar initialised from several values"
---

CxsCast deduced a class template's arguments for `T (args)` but left
`T {args}` alone (it needs the constructors' implicit guides, initializer
list ones first), so the bare template name stayed a scalar placeholder:
llvm CommandLineTest's `for (auto &[o, w] : {std::pair{"--bar", bar}, ...})`.

A braced T{...} is now deduced in the two phases of
[over.match.class.deduct], within what pxx knows: a class whose pattern
has an initializer-list constructor `T (std::initializer_list<P>,
defaulted...)` with P its first parameter deduces P from the first
element, as `auto l = {...}` does (std::vector{1, 2, 3} is vector<int>,
std::vector{it, it} vector<iterator>), and other class templates with an
initializer-list constructor are left as they were. Every other class
template resolves its explicit guides against the elements, as T (args)
does.

Not covered: the implicit guides from constructors in general (a class
template with no explicit guide, `Box{4.25}` or `Box(4.25)` for
`template <class T> struct Box { Box(T); }`, is still not deduced).

Test: cpp17/braced_class_template_argument_deduction_uses_the_guides_and_the_initializer_list_constructor.
