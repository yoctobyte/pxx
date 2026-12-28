/* A __attribute__((cleanup(fn))) variable declared in a for statement's
   init clause: its scope is the for statement, so fn runs once when the
   loop ends -- by its condition, a break, or a return out of it -- and not
   on a continue. Linux's scoped_guard() and scoped_cond_guard() are such
   loops (`for (class_T scope __cleanup(dtor) = ctor(); ...; ({ goto l; }))`),
   and the cleanup never ran: kernel/ptrace.c took cred_guard_mutex and
   never released it. main prints the running total of cleanup values
   after each case, as gcc does. */
#include <stdio.h>

static int n;
static void done(int *p) { n += *p; }

static int by_break(void)
{
    for (int s __attribute__((cleanup(done))) = 1; 1; )
        break;
    return 0;
}

static int by_else_break(void)
{
    for (int s __attribute__((cleanup(done))) = 10; 1; )
        if (!s) return 9; else { break; }
    return 0;
}

/* scoped_cond_guard's shape: the increment jumps to a label in the body */
static int by_goto_label(void)
{
    for (int s __attribute__((cleanup(done))) = 100; 1; ({ goto l; }))
        if (!s) { return 9; l: break; } else { }
    return 0;
}

static int by_return(void)
{
    for (int s __attribute__((cleanup(done))) = 1000; 1; )
        return 4;
    return 0;
}

/* three passes with continue, a body local cleaned each pass, then the
   condition ends the loop: the init's cleanup runs once */
static int by_condition(void)
{
    int i = 0;
    for (int s __attribute__((cleanup(done))) = 10000; i < 3; i++) {
        int t __attribute__((cleanup(done))) = 100000;
        if (i == 1) continue;
    }
    return i;
}

int main(void)
{
    by_break();      printf("%d ", n);
    by_else_break(); printf("%d ", n);
    by_goto_label(); printf("%d ", n);
    by_return();     printf("%d ", n);
    by_condition();  printf("%d\n", n);
    return 0;
}
