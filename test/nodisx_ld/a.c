/* tools/nodisx/ld -r test: main, a weak reference, a section of its own. */
#include <stdio.h>
static int counter;
int shared_val = 7;
extern int helper(int);
extern int weakfn(void) __attribute__((weak));
static const char *msg = "hello";
int __attribute__((section(".text.special"))) spec(int x) { return x * 3; }
int main(void) { counter = helper(5) + spec(2); printf("%s %d %d %d\n", msg, counter, shared_val, weakfn ? weakfn() : -1); return 0; }
