/* bug-c-time-as-a-function-value-is-undeclared */
#include <stdio.h>
#include <time.h>
typedef time_t (*TF)(time_t *);
static TF g = time; static const struct { const char *n; TF f; } tab[] = { { "t", time }, { "u", &time } };
struct S { int time; } s = { 3 };
static time_t call(TF f) { time_t t = 1; time_t r = f(&t); return r == t && r > 1000000; }
int main(void) { TF f = time; { int time = 5; printf("%d %d\n", time, s.time); } printf("%d %d %d %d %d %d\n", (int)call(time), (int)call(&time), (int)call(f), (int)call(g), (int)call(tab[0].f), (int)call(tab[1].f)); printf("%d\n", (time)(0) > 5); return f != time; }
