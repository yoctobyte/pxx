---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: __PRETTY_FUNCTION__ (and the new "note: in" line) wrote a template instance's substituted signature and pxx's internal "array 4 of char"; now the pattern's signature and g++'s array spelling
---

# __PRETTY_FUNCTION__ spells arrays and the pattern signature as g++

Follow-up to feature-cxx17-pretty-function-spells-the-signature-as-gxx.
g++ writes a template instance's signature in the template's terms
(`const char* n(const T&) [with T = char [4]]`). pxx wrote the
substituted types (`n(const char (&)[4])`), and arrays came out as
pxx's internal `array 4 of char`. The CxsError note
(`pascal26: note: in ...`) uses the same function, so a json census
note read `get_impl ... [with ValueType = array 4 of char]`.

Fix: compiler/cxx_sema.inc. CxsGnuSigType takes the pattern's function
type (CxtFuncPatternType for a function template instance, the pattern
member's type for a member of a class instance). CxsGnuDims and
CxsGnuType spell `char [4]`, `int [2][3]`, `int []`, `int (*)[5]` and
`const char (&)[2]`.

Test: test/cpp17/pretty_function_spells_array_types_and_the_pattern_parameters.
