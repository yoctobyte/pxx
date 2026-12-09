---
title: "C++17: `struct X<args> *p` outside a template header declared an empty specialization that replaced the instance"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: an elaborated template-id is a reference

gcc's generated `gt-ipa-modref.h`, included at the end of ipa-modref.cc,
writes:

```cpp
struct fast_function_summary<modref_summary*,va_gc> * x = (struct fast_function_summary<modref_summary*,va_gc> *)x_p;
```

The class-head parser took the template-id after `struct` as a new
(explicit-specialization-like) declaration: an empty struct chained as the
specialization for those arguments. The real instance's members were
gone, and `modref_summaries (symtab) : fast_function_summary <...>
(symtab)` failed with "no constructor of fast_function_summary takes
ptr(symbol_table)" at ipa-modref.cc:221.

Outside a template header (CpScope is not a template scope) and without
a definition, the elaborated type specifier now just names the
specialization. `template <> struct X<int>;` still declares one.

Test: `test/cpp17/elaborated_template_id_names_specialization.cpp` in the
`--cxx17` row.
