/* nanosleep interrupted by a signal returns -1 with errno = EINTR and the
   unslept remainder in rem; sleep returns the seconds left, usleep -1/EINTR;
   a sleeper that retries on EINTR (librumpuser's rumpuser_clock_sleep) sleeps
   through crtl's setxid broadcast (setuid from another thread signals every
   thread). nanosleep returned the raw -4 and zeroed rem, so the pxx-built
   rump kernel's kpause KASSERT (rv == 0) fired at every start (Rainyday on
   real hardware). gcc is the oracle. */
#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

static volatile sig_atomic_t hits;
static void on_alarm (int sig) { (void) sig; hits++; }

static void arm (long usec) {
  struct itimerval it;
  memset (&it, 0, sizeof it);
  it.it_value.tv_sec = usec / 1000000;
  it.it_value.tv_usec = usec % 1000000;
  setitimer (ITIMER_REAL, &it, 0);
}

static int retry_sleep (long msec) {
  /* rumpuser_clock_sleep's loop */
  struct timespec ts, rem;
  int rv;
  ts.tv_sec = msec / 1000;
  ts.tv_nsec = (msec % 1000) * 1000000L;
  do {
    rv = nanosleep (&ts, &rem);
    ts = rem;
  } while (rv == -1 && errno == EINTR);
  return rv;
}

static void *sleeper (void *arg) {
  *(int *) arg = retry_sleep (600);
  return 0;
}

int main (void) {
  struct sigaction sa;
  struct timespec ts, rem;
  pthread_t th;
  int r, e, tr = 99;
  unsigned left;

  memset (&sa, 0, sizeof sa);
  sa.sa_handler = on_alarm;
  sigemptyset (&sa.sa_mask);
  sa.sa_flags = 0;
  sigaction (SIGALRM, &sa, 0);

  ts.tv_sec = 3; ts.tv_nsec = 0;
  rem.tv_sec = -1; rem.tv_nsec = -1;
  arm (500000);
  errno = 0;
  r = nanosleep (&ts, &rem);
  e = errno;
  printf ("nanosleep %d %s rem_sec %ld rem_ok %d\n", r, e == EINTR ? "EINTR" : "other",
          (long) rem.tv_sec, rem.tv_sec == 2 && rem.tv_nsec > 0);

  arm (500000);
  left = sleep (3);
  printf ("sleep left %u\n", left);

  arm (300000);
  errno = 0;
  r = usleep (2000000);
  e = errno;
  printf ("usleep %d %s\n", r, e == EINTR ? "EINTR" : "other");

  ts.tv_sec = 0; ts.tv_nsec = 1000000;
  printf ("short %d\n", nanosleep (&ts, 0));
  ts.tv_nsec = 1000000000L;
  errno = 0;
  r = nanosleep (&ts, 0);
  printf ("bad %d %s\n", r, errno == EINVAL ? "EINVAL" : "other");

  pthread_create (&th, 0, sleeper, &tr);
  usleep (100000);
  r = setuid (getuid ());
  pthread_join (th, 0);
  printf ("setuid %d, sleeper %d, alarms %d\n", r, tr, (int) hits);
  return 0;
}
