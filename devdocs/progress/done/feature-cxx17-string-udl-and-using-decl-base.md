# feature: user-defined string literals; a base named by a using-declaration

Status: done

cmake (cmext/string_view, used all over Source/) writes `".framework/"_s`
for a cm::static_string_view. 47 census units stopped at "expected `)`/`;`
(at `_s`)".

- CpParsePrimary: a string literal followed by an identifier that starts with
  `_` and touches it (no space between) is `operator""_s(lit, len)`, the
  length in code units without the NUL, as an unsigned long.
- the mangler: `operator""_s` is `li2_s` ([mangle.operator-name]); it was
  emitted raw, quotes and all.
- the mem-initializer: a name declared by a using-declaration was always taken
  as `using B::B;` (inheriting constructors), its target's scope owner as the
  base. `using std::string_view;` then made the base "std". That branch now
  needs the target to be a class member.

Not done: numeric and character literal suffixes (`10ms`, `'c'_x`), the
template and raw literal operator forms.

Test: test/cpp17/string_udl_and_base_named_by_using_decl.cpp.
