/* With --dce an --emit-obj object keeps crtl's weak __pxx_ helpers only
   when it calls them: sum_of uses va_arg, so its helpers stay; built with
   -DNO_VA the object has none (they were all rooted as exports). */
#ifndef NO_VA
#include <stdarg.h>
int sum_of(int n, ...)
{
	va_list ap;
	int s = 0;
	va_start(ap, n);
	while (n-- > 0)
		s += va_arg(ap, int);
	va_end(ap);
	return s;
}
#endif
int twice(int x) { return x * 2; }
