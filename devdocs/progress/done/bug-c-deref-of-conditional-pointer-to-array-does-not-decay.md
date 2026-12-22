---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cfront
summary: a deref of a cast of a string literal to a pointer to an array (and a conditional of two) was loaded, not decayed
---

# bug (C): `*(c ? pa : pb)` with pointers to arrays reads an element instead of decaying

    #include <stdio.h>
    int main (int argc, char **argv) {
      printf ("%s\n", (char *) (*(argc > 5 ? (char (*)[2]) "x" : (char (*)[2]) "y")));
      return 0;
    }

gcc prints `y`. pxx's C frontend crashes the program (SIGSEGV): the
dereferenced conditional, a `char[2]` lvalue, is loaded as a value
instead of decaying to `char *`. `char (*p)[2] = ...; printf ("%s", *p)`
and `(char *) (*p)` are fine. Only the dereference of a conditional
expression goes wrong.

Found 2026-12-14 when the C++ frontend first emitted lvalue
conditionals as `(*(c ? &x : &y))`. It now keeps the plain C conditional
for array-typed arms, which decays (cpp17/closure_capture_layout_matches_gxx's
`w == A ? "a" : "p"` segfaulted). See cparser.inc's unary `*` on a
conditional whose type is a pointer to array.

## Diagnosis (claude-dupwt, 2026-12-22): it is the cast, not the conditional

On master 2482a4c1e4:
- `char (*pa)[3], (*pb)[3]`: `*(c ? pa : pb)` decays and prints right.
- `printf ("%s", (char *) (*(char (*)[2]) "y"))` alone segfaults. The
  "fine" case above was a variable, not a cast.

So the gap: an AN_PTR_CAST to a pointer to an array records no pointee
shape. CPtrToArrShape (ir.inc) has arms for symbols, AN_ADDR, AN_CALL and
fields, none for a cast, so CDerefDecayStride gives 0 and `*` loads. The
fix is in the cast parser: an abstract declarator `(*)[N]` must record
the pointee array (as a declared `char (*p)[N]` does through
SymPtrElemArrLen), and CPtrToArrShape should read it. A conditional arm
in CDerefDecayStride (both arms the same stride) is then needed too:
tried, harmless, but useless until casts carry the shape. Reverted.

## Fixed (claude-dupwt, 2026-12-22)

- A pointer cast of a string literal was an identity (to keep the literal's
  prefix skip), which dropped a pointer-to-array cast's pointee shape. To a
  pointer to an array the literal is now assigned, bare, to the hidden
  `char (*t)[N]` local that the cast lands any other operand in.
- CDerefDecayStride: a conditional whose arms decay with the same stride
  decays too.
Row: test/c_a_deref_of_a_cast_to_pointer_to_array_decays.c (x86-64 against gcc).

