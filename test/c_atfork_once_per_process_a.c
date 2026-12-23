/* Two pxx objects, each with crtl's thread runtime: its constructor
   registers its fork handler once per process, not once per object, so a
   program still has the pthread_atfork slots it asks for. cmake's 600
   objects used all 32 and libuv aborted on ENOMEM. */
#include <pthread.h>
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>
static int ran;
static void child (void) { ran++; }
int other_unit (void);
int main (void) {
  int i, fails = 0, st = 0;
  pid_t p;
  for (i = 0; i < 31; i++)
    if (pthread_atfork (0, 0, child) != 0) fails++;
  p = fork ();
  if (p == 0) _exit (ran);
  waitpid (p, &st, 0);
  printf ("fails=%d child_ran=%d other=%d\n", fails, WEXITSTATUS (st), other_unit ());
  return 0;
}
