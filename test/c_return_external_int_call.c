/* `return g(x);` of an external int call in an int function: the call's
   cdqe already sign-extends eax, so no second movsxd follows it. An
   unsigned call converted to int keeps its extension.
   feature-c-toybox-size-gap-literal-headers-call-realign-no-regalloc */
int g(int a, int b);
unsigned u(int a);
int f(int x) { return g(x, 2); }
int k(int x) { return u(x); }
