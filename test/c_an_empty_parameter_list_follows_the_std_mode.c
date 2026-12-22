/* f () leaves the parameters open before C23 and is f (void) from C23 on:
   accepted with -std=c99 to gnu17, "conflicting types" with c23 and gnu23.
   bug-c-conflicting-static-prototypes-accepted */
static int k (); static int k (int a) { return a; } int main (void) { return k (0); }
