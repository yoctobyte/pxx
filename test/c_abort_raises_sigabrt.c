/* abort() dies of SIGABRT; a handler runs first; a blocked or ignored SIGABRT
   does not save the process; atexit handlers and buffers stay behind.
   bug-c-crtl-abort-exits-134-instead-of-raising-sigabrt */
#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <unistd.h>
#include <elf.h>
#include <netinet/in.h>
#include <sys/resource.h>
#include <sys/wait.h>

static void h(int s) { (void)s; write(1, "handler\n", 8); }
static void bye(void) { write(1, "atexit\n", 7); }

static void child(int k) {
  sigset_t set;
  struct rlimit r = {0, 0};
  setrlimit(RLIMIT_CORE, &r);
  atexit(bye);
  if (k == 1) signal(SIGABRT, h);
  if (k == 2) { sigemptyset(&set); sigaddset(&set, SIGABRT); sigprocmask(SIG_BLOCK, &set, 0); }
  if (k == 3) signal(SIGABRT, SIG_IGN);
  abort();
}

int main(void) {
  int k, st;
  for (k = 0; k < 4; k++) {
    fflush(stdout);
    pid_t p = fork();
    if (p == 0) child(k);
    waitpid(p, &st, 0);
    printf("%d: %d %d\n", k, WIFSIGNALED(st), WIFSIGNALED(st) ? WTERMSIG(st) : -1);
  }
  printf("%x %x %d %d\n", NT_SIGINFO, NT_FILE, IPV6_MTU_DISCOVER, IPV6_MTU);
  return 0;
}
