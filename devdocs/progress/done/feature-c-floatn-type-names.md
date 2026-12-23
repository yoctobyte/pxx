---
title: "C: _Float32, _Float64, _Float32x, _Float64x and _Float128 are not type names"
status: done
area: c-frontend
created: 2026-12-22
---

glibc's headers use them when the compiler claims __GNUC__ >= 7 (stdlib.h
strtof32: "stray token at top level: '_Float32'"). The C++ front end has them.
The first four are float, double, double, long double.

Notes 2026-12-22: map the names only when __GNUC__ >= 7 is claimed (below that
glibc does `typedef float _Float32;` itself). _Float128 has no C type in pxx to
map to: long double has the same size but another format and another calling
convention, so it must not be used silently. Not urgent: tools/nodisx/gcc15
compiles C without the __GNUC__ 15 predefines.

## Done 2026-12-23 (claude-pxx)

The C lexer maps the names after preprocessing (so #ifdef does not see
them), only when __GNUC__ >= 7 is claimed (CPGnucMajor): _Float32 float,
_Float64 and _Float32x double, _Float64x long double (two tokens). _Float128
stays a name, an error where it is used as a type: the C front has no
binary128 type, and long double has another format and calling convention.
_Decimal32/64/128 likewise stay errors. Test c_floatn_type_names_are_the_standard_floating_types
(row c_floatn26) matches gcc: sizes 4 8 8 16, values, arithmetic.
