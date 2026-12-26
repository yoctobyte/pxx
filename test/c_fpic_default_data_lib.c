/* -fPIC without -fvisibility=hidden: a default-visibility variable this
   library defines is reached through the GOT, so `gcc -shared` takes the
   object and the executable's copy of it (a copy relocation) is the one the
   library reads and writes. ld refused the PC32 pxx wrote ("recompile with
   -fPIC"). A static and a hidden variable stay direct.
   feature-c-emit-obj-objects-can-go-into-a-shared-library */
int counter = 5;
static int calls;
__attribute__((visibility("hidden"))) int hidden_total = 100;
int get(void) { calls++; return counter; }
int (*fp(void))(void) { return get; }
int *addr(void) { return &counter; }
void bump(void) { counter++; hidden_total++; }
int stats(void) { return calls * 1000 + hidden_total; }
