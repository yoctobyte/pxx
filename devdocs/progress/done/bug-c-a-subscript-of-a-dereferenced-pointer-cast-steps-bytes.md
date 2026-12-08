---
slug: bug-c-a-subscript-of-a-dereferenced-pointer-cast-steps-bytes
track: C
prio: 20
type: bug
status: done
owner: pxx2
created: 2026-12-08
found-by: pxx2, prototyping lib/cxxrt (an Itanium vtable call written in C)
tags: [cfront, pointer-arithmetic, silent, codegen]
summary: "`(*(T **)e)[i]` -- a subscript of a dereferenced pointer CAST -- stepped one byte instead of sizeof(T *). Through a pointer VARIABLE (`void ***pp; (*pp)[i]`) it was right. IRPointerStride's AN_DEREF arm knew the pointer depth of an identifier only; a cast fell to the 1-byte default. The C vtable call `((fn)(*(void ***)obj)[2])(obj)` jumped to a pointer assembled from two neighbouring slots. Fixed: the arm reads the cast's alias row (AliasPtrDepth/PtrBaseTk/PtrBaseRec) as it reads a variable's SymTR."
---

# A subscript of a dereferenced pointer cast steps bytes

## Measured 2026-12-08

    void *q = (*(void ***)e)[2];      /* pxx: 2 bytes in; gcc: 16 */
    long  v = (*(long **)e)[2];       /* the same with long */
    void ***pp = (void ***)e; (*pp)[2]   /* right before and after */

The C prototype of the C++ runtime's catch matching called
`std::exception::what()` through `((what_fn)(*(void ***)e)[2])(e)` and
crashed on `call *%r11` with r11 = 0xb3f000007ffff7cd: the bytes of a
libstdc++ address read two bytes off.

## Fix

ir.inc IRPointerStride, AN_DEREF arm: an AN_PTR_CAST operand answers from
its alias row exactly as an AN_IDENT answers from SymTR (depth > 2: a
pointer; depth 2: the base type or record).

Row c_dcsub26 / c_dcsub26_i386 (test/c_deref_cast_subscript.c): calls,
void*, char*, long and struct element forms, `&(...)[i]` and
`*((...) + i)`, against gcc on x86-64 and i386. The compiler before the fix
crashes on it.
