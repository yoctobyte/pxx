/* A file-scope variable used in a body above its declaration is undeclared
   there (C 6.2.1: its scope begins after the declarator). pxx compiled this
   and returned 42. bug-c-use-before-declaration-accepted */
int f(void) { return later + 1; }
static int later = 41;
int main(void) { return f(); }
