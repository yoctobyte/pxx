---
summary: "In a member function, `sizeof (W<decltype (AT)>::type)` with AT a data member (implicit this): the qualifier depends on nothing, but the parser cannot resolve decltype (AT) before sema knows the member function, takes `W<...>::type` for a value and fails: \"`type` is not a value\" (the pin: \"a dependent name outside a template instantiation\"). g++ compiles it. Found while fixing cmake's cmQtAutoGenInitializer (`decltype (this->AutogenTarget.Parallel)`)."
type: bug
track: C++
prio: 40
status: done
created: 2026-12-23
found-by: claude-dupwt
tags: [cxx17, decltype, parser]
blocked-by: []
---
# A qualified name through decltype of an implicit member reads as a value

```cpp
template <class X> struct W { using type = int; };
struct M { struct T { unsigned P = 0; } AT; int f (); };
int M::f () { return (int) sizeof (W<decltype (AT)>::type); }
```

CpResolvedQualIsType leaves a decltype that uses `this` (written or
implied) undecided since the cmake fix, because resolving it while parsing
evaluated `this` outside sema's member function. Undecided, a qualified
name with no declarator after it reads as a value. A fix needs the parser
to know `this`'s class while parsing a member function body (it does know
the scope), or a type/value choice deferred to sema.

Done 2026-12-24: sema finds `this` from a block of a member body (CxsDecltypeIn walks the block scopes up), and the parser resolves such a decltype in a member body (CpInMemberBody). Test cases in cpp17/a_decltype_inside_a_template_id_qualifier_names_a_type_outside_templates.
