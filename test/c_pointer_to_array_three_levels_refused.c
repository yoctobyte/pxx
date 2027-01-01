/* three pointer levels above an array: a clear error, not a wrong read */
typedef int (*P)[4];
int a[4];
int main(void) { P p = &a, *q = &p, **r = &q; return (***r)[1]; }
