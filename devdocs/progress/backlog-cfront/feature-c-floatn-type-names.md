---
title: "C: _Float32, _Float64, _Float32x, _Float64x and _Float128 are not type names"
status: open
area: c-frontend
created: 2026-12-22
---

glibc's headers use them when the compiler claims __GNUC__ >= 7 (stdlib.h
strtof32: "stray token at top level: '_Float32'"). The C++ front end has them.
The first four are float, double, double, long double.
