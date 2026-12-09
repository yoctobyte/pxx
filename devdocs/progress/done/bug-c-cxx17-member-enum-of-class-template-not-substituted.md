---
title: "C++17: a class template's member enum kept the pattern's type in instance members (silent: a template ctor won)"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: `opt_mode<T>::from_int` in an instance's constructor

gcc machmode.h:

```cpp
template <typename T> class opt_mode {
  enum from_int { dummy = MAX_MACHINE_MODE };
  opt_mode (from_int m);
  template <typename U> opt_mode (const U &m) : m_mode (T (m)) {}
};
```

`CxtDependent` counted a class nested in a template pattern as dependent,
but not an enum. An instance's member functions therefore kept the
pattern's `from_int` in their signatures. `opt_mode<X>::from_int`, the
instance's own enum, did not convert to it, so the non-template
constructor was not viable and the constructor template won. That is a
silent miscompile where its body compiles. In gcc its body does not
compile, giving "no viable function for a call to scalar_int_mode" at
machmode.h:270 (optabs-query.cc and every unit that reaches it). Enums now
count as well.

Also: CxtDeduceConv read `CtTSub[CxtFuncPatternType (tmpl)]`. The call can
grow the type arrays, and `A[f()]` reads A's old block (pxx2's
finding), so the call now goes into a local first.

Test: `test/cpp17/member_enum_of_class_template_in_ctor.cpp` in the
`--cxx17` row.
