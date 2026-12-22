---
title: "C: __GNUC_STDC_INLINE__ is not defined, so every object that includes gmp.h exports its inline functions"
status: done
area: c-frontend
created: 2026-12-22
---

gmp.h writes `extern __inline__ __attribute__ ((__gnu_inline__))` only when
__GNUC_STDC_INLINE__ is defined, plain `extern __inline__` otherwise. pxx
claims __GNUC__ and follows C99 inline, where the plain form is an external
definition: a pxx-built libgmp.a did not link (multiple definition of
__gmpz_abs ...), which stopped the gcc 15 build at mpfr's configure.
Defined now unless -std is C90 (there __GNUC_GNU_INLINE__, as before).
Row c_stdcinl26.
