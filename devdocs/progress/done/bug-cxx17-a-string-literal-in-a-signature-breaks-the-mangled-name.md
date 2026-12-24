---
slug: bug-cxx17-a-string-literal-in-a-signature-breaks-the-mangled-name
track: C
prio: 40
type: bug
status: done
created: 2026-12-24
owner: claude-dupwt
summary: "decltype(P(\"\", int(I))) in a template's signature gave a stray token in the C stage"
---

# A string literal in a signature breaks the mangled name

`template <int... I> L<decltype(P("", int(I)))...> f(Seq<I...>)` stopped with
"stray token at top level": CxbExpr had no arm for a string literal and its text
went into the symbol. It is a braced `const char[N]` now, the bytes as unsigned
numbers and trailing zeros left out, as in g++ 15 (`tlA4_KcL..97EL..0EL..98EE`).
The literal's part compared with nm on eight signatures: the same. The whole
symbol still differs where the call around it is not type-dependent:
bug-cxx17-an-expression-that-is-not-type-dependent-is-mangled-unresolved.

Left: a wide literal (`L"ab"`) there is refused by name; g++ writes the bytes of
its memory image.

Test: cpp17/string_literal_in_a_signature.
