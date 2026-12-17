---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: Refs[0].size() on a constexpr array of StringRef, and __builtin_strlen of a literal through a constexpr function, did not fold; StringRefTest.StringLiteral read 0, and a failed integral_constant argument was spelled into a C name
---

# A constexpr array element object and __builtin_strlen did not fold

Two gaps remained after the constexpr-object fix:

- The object a member call or member read runs on was tracked as a
  variable, so an element of a constexpr array (`StringRefs[0].size ()`)
  had none. CxeObjectInit now tracks it by its initializer node: a
  variable's, the k-th element of a constexpr array's braces, or the
  construction a string literal converts through. CxeThisInit
  replaces CxeThisVar.
- `__builtin_strlen` was not evaluated. llvm's
  `StringRef (const char *Str) : Length (Str ? strLen (Str) : 0)` needs
  it. CxeBitBuiltin now counts the characters of a pointer into a
  constant string or array.

Before the fix, `integral_constant<unsigned long, f ("abcd")>` failed to
fold, and the emitter wrote the expression into a mangled name, which
broke the C (`stray token ... EEE5valueE`). ADT StringRefTest.StringLiteral
now passes: StringRefTest and IntTest are 53/53.

Test: test/cpp17/constexpr_array_element_object_and_builtin_strlen_fold.
