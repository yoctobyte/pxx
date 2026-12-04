/* waitid with idtype_t, sigqueue carrying a value to an SA_SIGINFO handler,
   struct sigevent's glibc layout, and the SPLICE_F_* flags: the systemd
   census tail's sd-event, signal and pipe users. */
#define _GNU_SOURCE 1
#include <sys/wait.h>
#include <signal.h>
#include <stdio.h>
#include <stddef.h>
#include <unistd.h>
#include <fcntl.h>
static volatile int got_val = -1, got_code = 0;
static void h(int sig, siginfo_t *si, void *uc) { (void)sig; (void)uc; got_val = si->si_value.sival_int; got_code = si->si_code; }
int main(void) {
  siginfo_t si;
  struct sigaction sa;
  union sigval v;
  pid_t c = fork();
  if (c == 0) _exit(7);
  printf("waitid %d", waitid(P_PID, (id_t)c, &si, WEXITED));
  printf(" %d %d %d\n", si.si_pid == c, si.si_code == CLD_EXITED, si.si_status);
  sa.sa_sigaction = h; sa.sa_flags = SA_SIGINFO; sigemptyset(&sa.sa_mask);
  sigaction(SIGUSR1, &sa, NULL);
  v.sival_int = 42;
  printf("sigqueue %d", sigqueue(getpid(), SIGUSR1, v));
  printf(" %d %d\n", got_val, got_code == SI_QUEUE);
  printf("sigevent %d %d %d %d %d\n", (int)sizeof(struct sigevent),
         (int)offsetof(struct sigevent, sigev_signo), (int)offsetof(struct sigevent, sigev_notify),
         (int)offsetof(struct sigevent, _sigev_un), SIGEV_THREAD_ID);
  printf("splice %d %d %d %d %d\n", SPLICE_F_MOVE, SPLICE_F_NONBLOCK, SPLICE_F_MORE, SPLICE_F_GIFT, P_PIDFD);
  return 0;
}
