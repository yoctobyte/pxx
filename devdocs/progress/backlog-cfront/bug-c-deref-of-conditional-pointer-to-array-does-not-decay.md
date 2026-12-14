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
