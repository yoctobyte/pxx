/* A discarded read through memory is made, as C11 6.7.3p7 requires for a
   volatile object: `(void)p[0];`, `(void)*p;`, `(void)s->f;` and a bare
   `*p;` each touch a PROT_NONE page and fault once. pxx pruned them, so a
   loop polling a register or waiting for a fault never did either
   (Rainyday's smptest). `(void)argc;` stays harmless. Against gcc.
   bug-c-a-discarded-volatile-read-is-pruned */
#include <setjmp.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>

struct regs { int status; int data; };
static volatile char *page;
static volatile int *ip;
static volatile struct regs *rp;
static sigjmp_buf jb;
static int faults;

static void on_segv(int s)
{
    (void)s;
    faults++;
    siglongjmp(jb, 1);
}

int main(int argc, char **argv)
{
    struct sigaction sa;
    (void)argc;
    (void)argv;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = on_segv;
    sa.sa_flags = SA_NODEFER;
    sigaction(SIGSEGV, &sa, 0);
    page = mmap(0, 4096, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    ip = (volatile int *)page;
    rp = (volatile struct regs *)page;
    if (sigsetjmp(jb, 1) == 0) (void)page[0];
    printf("index: %d\n", faults);
    if (sigsetjmp(jb, 1) == 0) (void)*ip;
    printf("deref: %d\n", faults);
    if (sigsetjmp(jb, 1) == 0) (void)rp->status;
    printf("field: %d\n", faults);
    if (sigsetjmp(jb, 1) == 0) *ip;
    printf("bare: %d\n", faults);
    return 0;
}
