/* lib/cxxrt under threads: test/cxx/cxxrt_threads.cpp lowered by hand.
   Four threads throw and catch at once (nested try, rethrow, a destructor
   registered on the way); the runtime's state is _Thread_local, so each
   thread sees only its own exceptions. Compared with g++'s build. */
#include <stdio.h>
#include <pthread.h>
#include "../lib/cxxrt/pxx_cxxrt.c"

static int sums[4], dtors[4];

struct Guard { int t; };
static void Guard_dtor(void *self) { dtors[((struct Guard *)self)->t]++; }

static void work(int t, int i)
{
  struct Guard g;
  pxx_cxx_cleanup cg;
  g.t = t;
  pxx_cxx_cleanup_push(&cg, Guard_dtor, &g);
  if (i % 3 == 0) {
    int *e = pxx_cxx_alloc_exception(sizeof(int));
    *e = t * 1000 + i;
    pxx_cxx_throw(e, _ZTIi, 0);
  }
  if (i % 3 == 1) _ZSt21__throw_runtime_errorPKc("r");
  pxx_cxx_cleanup_pop(&cg, 1);
}

static void *run(void *arg)
{
  int t = (int)(long)arg;
  int i;
  for (i = 0; i < 20000; i++) {
    pxx_cxx_frame fo;
    void *adj;
    if (setjmp(fo.jb) == 0) {
      pxx_cxx_try_enter(&fo);
      { pxx_cxx_frame fi;
        if (setjmp(fi.jb) == 0) { pxx_cxx_try_enter(&fi); work(t, i); pxx_cxx_try_leave(&fi); }
        else if (pxx_cxx_catch_match(_ZTISt9exception, &adj)) {
          pxx_cxx_begin_catch(); sums[t] += 1; pxx_cxx_rethrow();
        } else pxx_cxx_resume(); }
      pxx_cxx_try_leave(&fo);
    } else if (pxx_cxx_catch_match(_ZTIi, &adj)) {
      pxx_cxx_begin_catch(); sums[t] += *(int *)adj - t * 1000 - i + 2; pxx_cxx_end_catch();
    } else if (pxx_cxx_catch_match(_ZTISt13runtime_error, &adj)) {
      pxx_cxx_begin_catch(); sums[t] += 3; pxx_cxx_end_catch();
    } else pxx_cxx_resume();
  }
  return 0;
}

int main(void)
{
  pthread_t th[4];
  long t;
  for (t = 0; t < 4; t++) pthread_create(&th[t], 0, run, (void *)t);
  for (t = 0; t < 4; t++) pthread_join(th[t], 0);
  for (t = 0; t < 4; t++) printf("thread %d: sum %d dtors %d\n", (int)t, sums[t], dtors[t]);
  printf("uncaught %d\n", pxx_cxx_uncaught_exceptions());
  return 0;
}
