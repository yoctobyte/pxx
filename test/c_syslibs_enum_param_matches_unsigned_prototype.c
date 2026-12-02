/* Under --system-libs a prototype whose parameter is `unsigned int` and a
   definition whose parameter is an enum (compatible: C 6.7.2.2p4, gcc gives
   an enum with no negative constant `unsigned int`) are ONE function.
   drm-kmod's __drm_dev_dbg. The definition got a second row, so calls went to
   an undefined import and the body was emitted under no symbol.
   bug-c-system-libs-a-definition-whose-enum-parameter-is-the-prototypes-unsigned-int-is-dropped
   Expected output is gcc's. */
#include <stdio.h>
#include <stdarg.h>

enum cat { CAT_CORE, CAT_DRIVER, CAT_KMS };

void dbg(const char *func, unsigned int category, const char *fmt, ...);
static unsigned scale(unsigned int x);

void caller_before(void) { dbg("before", CAT_KMS, "%d+%d\n", 2, 3); }

void dbg(const char *func, enum cat category, const char *fmt, ...)
{
    va_list ap;
    printf("[%s %u] ", func, (unsigned)category);
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
}

static unsigned scale(enum cat x) { return (unsigned)x * 10u; }

int main(void)
{
    caller_before();
    dbg("main", CAT_DRIVER, "%s\n", "ok");
    printf("%u %u\n", scale(CAT_CORE), scale(CAT_KMS));
    return 0;
}
