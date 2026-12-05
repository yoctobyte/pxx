/* __builtin_va_list named for the first time inside a function body, with
   no typedef at file scope: pxx pulled crtl's <stdarg.h> in just above that
   line, inside the body ("undeclared identifier 'ap'").
   bug-c-builtin-va-list-first-named-inside-a-function-body-pulls-stdarg-h-into-the-body */
int printf(const char *fmt, ...);   /* no header: <stdio.h> names __builtin_va_list at file scope and hides the bug */

static int sumv(int n, ...)
{
  __builtin_va_list ap;
  int i, s = 0;
  __builtin_va_start(ap, n);
  for (i = 0; i < n; i++)
    s += __builtin_va_arg(ap, int);
  __builtin_va_end(ap);
  return s;
}

int main(void)
{
  printf("%d %d\n", sumv(3, 10, 20, 30), sumv(0));
  return 0;
}
