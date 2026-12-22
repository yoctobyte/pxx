/* -fPIC: a pxx object compiled against glibc's headers goes into a shared
   library (gcc -shared) and a gcc-built main uses it. Its thread-locals are
   initial-exec (R_X86_64_GOTTPOFF, a static one too) and pxx's runtime
   helpers are hidden, so the library exports only these four names.
   The row: c_fpic_shared_library (main in c_fpic_shared_library_main.c).
   feature-c-emit-obj-objects-can-go-into-a-shared-library */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
static __thread int counter;
__thread int shared_tls = 5;
int lib_bump(void) { counter += 2; shared_tls++; return counter * 100 + shared_tls; }
int lib_fmt(char *buf, int n)
{
    char *d = strdup("dup");
    int r = snprintf(buf, n, "v%d-%s-%zu", lib_bump(), d, strlen(d));
    free(d);
    return r;
}
char *lib_owned(void) { return strdup("freed-by-main"); }
