/* i386 -fno-pic --emit-obj: a call to a function defined elsewhere is
   `call ext` relocated R_386_PC32 against the external's symbol, as gcc
   -fno-pic emits it, where it was a PC anchor and an indirect call through
   this object's GOT slot (12 bytes, and ebx kept live for the anchor). What
   must hold: cdecl and regparm callees defined by the other object, libc's
   variadic printf and strlen, the result of each, the caller's callee-saved
   registers, and an external's ADDRESS (still through its slot) next to the
   direct calls. A gcc -m32 main (_main.c) links it. */
#include <stdio.h>
#include <string.h>

int ext_add(int a, int b);
__attribute__((regparm(3))) int ext_mix(int a, int b, int c);
typedef int (*binop)(int, int);

int nd_run(int x)
{
    int r = ext_add(x, 5);
    binop f = ext_add;
    r += ext_mix(r, 2, 3);
    r += f(1, 1);
    r += (int)strlen("seven");
    printf("nd %d\n", r);
    return r * 2;
}
