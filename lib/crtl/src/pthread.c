/* SPDX-License-Identifier: Zlib */
/*
 * C runtime: pthread — libc-free bridge to the PXX PAL. See pthread.h.
 *
 * Mutex + self/equal are 1:1 forwards to the Pascal bridge (palpthread.pas over
 * palsync/palthread). create/join need the 32-byte TThreadHandle preserved from
 * spawn to join, but POSIX pthread_create hands back only a pthread_t (the tid),
 * so this file keeps a small tid->handle registry. The handle bytes stay OPAQUE
 * to C — Pascal writes them in create and reads them in join — so the Pascal
 * record vs C struct layout never has to match.
 */

#include <pthread.h>
#include <setjmp.h>   /* pthread_exit unwinds to the thread's trampoline */
#include <stdlib.h>
#include <string.h>
#include <sched.h>
#include <errno.h>    /* ENOMEM from pthread_atfork */
#include <unistd.h>   /* fork() and __crtl_atfork_hook live in unistd.c */
#include <sys/syscall.h>  /* SYS_arch_prctl, for a thread's ELF TLS block */
#include <signal.h>   /* sigaction, pthread_kill: asynchronous cancellation */
#include <fcntl.h>    /* open, for another thread's /proc comm */
#include <sys/prctl.h> /* PR_SET_NAME / PR_GET_NAME */

/* Pascal bridge (lib/rtl/palpthread.pas), bound case-insensitively by name. */
extern void      __pxx_pmutex_init(void *m);
extern void      __pxx_pmutex_lock(void *m);
extern void      __pxx_pmutex_unlock(void *m);
extern int       __pxx_pmutex_trylock(void *m);       /* 0 = acquired, 16 = EBUSY */
extern long long __pxx_pthread_self(void);
extern long long __pxx_pthread_create(void *h, void *(*start)(void *), void *arg);
extern void      __pxx_pthread_join(void *h);
extern int       __pxx_pthread_exited(void *h);
extern void      __pxx_pcond_init(void *c);
extern void      __pxx_pcond_signal(void *c);
extern void      __pxx_pcond_broadcast(void *c);
extern void      __pxx_pcond_wait(void *c, void *m);
extern int       __pxx_pcond_timedwait(void *c, void *m, long long ns);
extern void      __pxx_ponce(void *ctl, void (*proc)(void));
extern long long __pxx_pmonotonic_ns(void);

/* ---- mutex ---- */

/* A RECURSIVE mutex is the futex lock plus an owner tid and a depth: the owner
 * re-locking only counts. __owner is written only by the thread holding the
 * lock, so a thread comparing it with its own tid can only match an entry it
 * made itself. */
/* ---- kernel (PI futex) mutexes: PRIO_INHERIT and/or ROBUST ----
   The attribute's __type carries the type in its low byte and these flags
   above it; a mutex made with PI or ROBUST gets CRTL_MX_KERNEL and takes the
   crtl_k* paths below. Its __state is the PI futex word (owner tid, plus the
   kernel's WAITERS and OWNER_DIED bits), __count is the recursion depth, and
   __owner is the robustness state: 0 consistent, 1 inconsistent (EOWNERDEAD
   was returned and pthread_mutex_consistent not yet called), 2 not
   recoverable. A robust one is linked into its owner thread's robust list
   through a node in the mutex's padding; the list head is registered with
   set_robust_list at each thread's start (and the main thread's at load),
   as glibc does, and again in a fork child. Entries carry bit 0: PI.
   feature-crtl-robust-and-pi-mutex-attributes */
#define CRTL_MX_TYPE     0xff
#define CRTL_MX_PI       0x100
#define CRTL_MX_ROBUST   0x200
#define CRTL_MX_PSHARED  0x400
#define CRTL_MX_KERNEL   0x800
#define CRTL_FX_LOCK_PI     6
#define CRTL_FX_UNLOCK_PI   7
#define CRTL_FX_TRYLOCK_PI  8
#define CRTL_FX_PRIVATE     128
#define CRTL_FX_OWNER_DIED  0x40000000u
#define CRTL_FX_TID_MASK    0x3fffffffu
#if defined(__x86_64__) || defined(__i386__)
#define CRTL_HAS_ROBUST 1
#endif

struct crtl_rhead { void *next; long off; void *pending; };
static __thread struct crtl_rhead crtl_rh;

static void crtl_robust_register(void)
{
#ifdef CRTL_HAS_ROBUST
  crtl_rh.next = &crtl_rh;
  crtl_rh.off = (long)((char *)&((pthread_mutex_t *)0)->__state -
                       (char *)&((pthread_mutex_t *)0)->__pxx_pad[0]);
  crtl_rh.pending = 0;
  syscall(SYS_set_robust_list, (long)&crtl_rh, (long)sizeof crtl_rh);
#endif
}

#ifdef CRTL_HAS_ROBUST
#define CRTL_NODE(m) ((void *)&(m)->__pxx_pad[0])
#endif

static int crtl_kop(pthread_mutex_t *m, int op)
{
  return op | ((m->__type & CRTL_MX_PSHARED) ? 0 : CRTL_FX_PRIVATE);
}

/* After the word is ours: link a robust one, then report a dead owner. */
static int crtl_kacquired(pthread_mutex_t *m)
{
  unsigned int w;
#ifdef CRTL_HAS_ROBUST
  if (m->__type & CRTL_MX_ROBUST) {
    void *node = CRTL_NODE(m);
    *(void **)node = crtl_rh.next;
    crtl_rh.next = (void *)((unsigned long)node | 1);
    crtl_rh.pending = 0;
  }
#endif
  m->__count = 1;
  if (m->__owner == 2) {                     /* made unrecoverable meanwhile */
    m->__count = 0;
    pthread_mutex_unlock(m);
    return ENOTRECOVERABLE;
  }
  w = (unsigned int)m->__state;
  if (w & CRTL_FX_OWNER_DIED) {
    while (!__sync_bool_compare_and_swap(&m->__state, (int)w, (int)(w & ~CRTL_FX_OWNER_DIED)))
      w = (unsigned int)m->__state;
    m->__owner = 1;
    return EOWNERDEAD;
  }
  return 0;
}

static int crtl_klock(pthread_mutex_t *m, int try_only)
{
  int tid = (int)syscall(SYS_gettid);
  if (m->__owner == 2) return ENOTRECOVERABLE;
  if (((unsigned int)m->__state & CRTL_FX_TID_MASK) == (unsigned int)tid) {
    if ((m->__type & CRTL_MX_TYPE) == PTHREAD_MUTEX_RECURSIVE) { m->__count++; return 0; }
    return try_only ? EBUSY : EDEADLK;
  }
#ifdef CRTL_HAS_ROBUST
  if (m->__type & CRTL_MX_ROBUST)
    crtl_rh.pending = (void *)((unsigned long)CRTL_NODE(m) | 1);
#endif
  if (__sync_bool_compare_and_swap(&m->__state, 0, tid)) return crtl_kacquired(m);
  for (;;) {
    long r = syscall(SYS_futex, (long)&m->__state,
                     (long)crtl_kop(m, try_only ? CRTL_FX_TRYLOCK_PI : CRTL_FX_LOCK_PI),
                     0L, 0L, 0L, 0L);
    if (r == 0) return crtl_kacquired(m);
    if (errno == EINTR && !try_only) continue;
#ifdef CRTL_HAS_ROBUST
    crtl_rh.pending = 0;
#endif
    if (try_only && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EDEADLK)) return EBUSY;
    return errno;
  }
}

static int crtl_kunlock(pthread_mutex_t *m)
{
  int tid = (int)syscall(SYS_gettid);
  if (((unsigned int)m->__state & CRTL_FX_TID_MASK) != (unsigned int)tid) return EPERM;
  if ((m->__type & CRTL_MX_TYPE) == PTHREAD_MUTEX_RECURSIVE && --m->__count > 0) return 0;
  m->__count = 0;
  if (m->__owner == 1) m->__owner = 2;      /* unlocked while inconsistent */
#ifdef CRTL_HAS_ROBUST
  if (m->__type & CRTL_MX_ROBUST) {
    void *node = CRTL_NODE(m);
    void **p = &crtl_rh.next;
    crtl_rh.pending = (void *)((unsigned long)node | 1);
    while ((void *)((unsigned long)*p & ~1UL) != (void *)&crtl_rh) {
      void *e = (void *)((unsigned long)*p & ~1UL);
      if (e == node) { *p = *(void **)node; break; }
      p = (void **)e;
    }
  }
#endif
  if (!__sync_bool_compare_and_swap(&m->__state, tid, 0))
    syscall(SYS_futex, (long)&m->__state, (long)crtl_kop(m, CRTL_FX_UNLOCK_PI), 0L, 0L, 0L, 0L);
#ifdef CRTL_HAS_ROBUST
  crtl_rh.pending = 0;
#endif
  return 0;
}

int pthread_mutex_consistent(pthread_mutex_t *m) {
  if (!(m->__type & CRTL_MX_ROBUST) || m->__owner != 1) return EINVAL;
  m->__owner = 0;
  return 0;
}

int pthread_mutex_init(pthread_mutex_t *m, const pthread_mutexattr_t *attr) {
  int t = attr ? attr->__type : PTHREAD_MUTEX_NORMAL;
  __pxx_pmutex_init(m);
  if (t & (CRTL_MX_PI | CRTL_MX_ROBUST)) {
    m->__state = 0;
    m->__type = t | CRTL_MX_KERNEL;
  } else
    m->__type = t & CRTL_MX_TYPE;
  m->__owner = 0;
  m->__count = 0;
  return 0;
}
int pthread_mutex_destroy(pthread_mutex_t *m) { (void)m; return 0; }  /* futex: no teardown */

int pthread_mutex_lock(pthread_mutex_t *m) {
  if (m->__type & CRTL_MX_KERNEL) return crtl_klock(m, 0);
  if (m->__type == PTHREAD_MUTEX_RECURSIVE) {
    long self = (long)__pxx_pthread_self();
    if (m->__owner == self) { m->__count++; return 0; }
    __pxx_pmutex_lock(m);
    m->__owner = self;
    m->__count = 1;
    return 0;
  }
  __pxx_pmutex_lock(m);
  return 0;
}
int pthread_mutex_unlock(pthread_mutex_t *m) {
  if (m->__type & CRTL_MX_KERNEL) return crtl_kunlock(m);
  if (m->__type == PTHREAD_MUTEX_RECURSIVE) {
    if (m->__owner != (long)__pxx_pthread_self()) return 1;   /* EPERM */
    if (--m->__count > 0) return 0;
    m->__owner = 0;
  }
  __pxx_pmutex_unlock(m);
  return 0;
}
int pthread_mutex_trylock(pthread_mutex_t *m) {
  int r;
  if (m->__type & CRTL_MX_KERNEL) return crtl_klock(m, 1);
  if (m->__type == PTHREAD_MUTEX_RECURSIVE) {
    long self = (long)__pxx_pthread_self();
    if (m->__owner == self) { m->__count++; return 0; }
    r = __pxx_pmutex_trylock(m);
    if (r == 0) { m->__owner = self; m->__count = 1; }
    return r;
  }
  return __pxx_pmutex_trylock(m);
}

int pthread_mutexattr_init(pthread_mutexattr_t *a)    { a->__type = PTHREAD_MUTEX_NORMAL; return 0; }
int pthread_mutexattr_destroy(pthread_mutexattr_t *a) { (void)a; return 0; }
int pthread_mutexattr_settype(pthread_mutexattr_t *a, int t) {
  if (t < PTHREAD_MUTEX_NORMAL || t > PTHREAD_MUTEX_ERRORCHECK) return 22;  /* EINVAL */
  a->__type = (a->__type & ~CRTL_MX_TYPE) | t;
  return 0;
}
int pthread_mutexattr_gettype(const pthread_mutexattr_t *a, int *t) {
  *t = a->__type & CRTL_MX_TYPE;
  return 0;
}
int pthread_mutexattr_setprotocol(pthread_mutexattr_t *a, int p) {
  if (p == PTHREAD_PRIO_NONE) a->__type &= ~CRTL_MX_PI;
  else if (p == PTHREAD_PRIO_INHERIT) a->__type |= CRTL_MX_PI;
  else if (p == PTHREAD_PRIO_PROTECT) return ENOTSUP;
  else return EINVAL;
  return 0;
}
int pthread_mutexattr_getprotocol(const pthread_mutexattr_t *a, int *p) {
  *p = (a->__type & CRTL_MX_PI) ? PTHREAD_PRIO_INHERIT : PTHREAD_PRIO_NONE;
  return 0;
}
int pthread_mutexattr_setrobust(pthread_mutexattr_t *a, int r) {
  if (r == PTHREAD_MUTEX_STALLED) a->__type &= ~CRTL_MX_ROBUST;
  else if (r == PTHREAD_MUTEX_ROBUST) {
#ifdef CRTL_HAS_ROBUST
    a->__type |= CRTL_MX_ROBUST;
#else
    return ENOTSUP;
#endif
  } else return EINVAL;
  return 0;
}
int pthread_mutexattr_getrobust(const pthread_mutexattr_t *a, int *r) {
  *r = (a->__type & CRTL_MX_ROBUST) ? PTHREAD_MUTEX_ROBUST : PTHREAD_MUTEX_STALLED;
  return 0;
}
int pthread_mutexattr_setpshared(pthread_mutexattr_t *a, int s) {
  if (s == PTHREAD_PROCESS_PRIVATE) a->__type &= ~CRTL_MX_PSHARED;
  else if (s == PTHREAD_PROCESS_SHARED) a->__type |= CRTL_MX_PSHARED;
  else return EINVAL;
  return 0;
}
int pthread_mutexattr_getpshared(const pthread_mutexattr_t *a, int *s) {
  *s = (a->__type & CRTL_MX_PSHARED) ? PTHREAD_PROCESS_SHARED : PTHREAD_PROCESS_PRIVATE;
  return 0;
}

/* ---- reader-writer lock (see pthread.h) ---- */

int pthread_rwlock_init(pthread_rwlock_t *rw, const pthread_rwlockattr_t *attr) {
  (void)attr;
  __pxx_pmutex_init(&rw->__lock);
  __pxx_pcond_init(&rw->__seq);
  rw->__readers = 0; rw->__writer = 0; rw->__wwait = 0;
  return 0;
}
int pthread_rwlock_destroy(pthread_rwlock_t *rw) { (void)rw; return 0; }

int pthread_rwlock_rdlock(pthread_rwlock_t *rw) {
  __pxx_pmutex_lock(&rw->__lock);
  while (rw->__writer || rw->__wwait) __pxx_pcond_wait(&rw->__seq, &rw->__lock);
  rw->__readers++;
  __pxx_pmutex_unlock(&rw->__lock);
  return 0;
}
int pthread_rwlock_tryrdlock(pthread_rwlock_t *rw) {
  int r = 16;   /* EBUSY */
  __pxx_pmutex_lock(&rw->__lock);
  if (!rw->__writer && !rw->__wwait) { rw->__readers++; r = 0; }
  __pxx_pmutex_unlock(&rw->__lock);
  return r;
}
int pthread_rwlock_wrlock(pthread_rwlock_t *rw) {
  __pxx_pmutex_lock(&rw->__lock);
  rw->__wwait++;
  while (rw->__writer || rw->__readers) __pxx_pcond_wait(&rw->__seq, &rw->__lock);
  rw->__wwait--;
  rw->__writer = 1;
  __pxx_pmutex_unlock(&rw->__lock);
  return 0;
}
int pthread_rwlock_trywrlock(pthread_rwlock_t *rw) {
  int r = 16;   /* EBUSY */
  __pxx_pmutex_lock(&rw->__lock);
  if (!rw->__writer && !rw->__readers) { rw->__writer = 1; r = 0; }
  __pxx_pmutex_unlock(&rw->__lock);
  return r;
}
/* Whichever kind it held: a writer clears the flag, the last reader leaves.
   Broadcast, since readers and a writer may both be waiting. */
int pthread_rwlock_unlock(pthread_rwlock_t *rw) {
  __pxx_pmutex_lock(&rw->__lock);
  if (rw->__writer) rw->__writer = 0;
  else if (rw->__readers > 0) rw->__readers--;
  __pxx_pcond_broadcast(&rw->__seq);
  __pxx_pmutex_unlock(&rw->__lock);
  return 0;
}
int pthread_rwlockattr_init(pthread_rwlockattr_t *a)    { a->__kind = 0; return 0; }
int pthread_rwlockattr_destroy(pthread_rwlockattr_t *a) { (void)a; return 0; }

/* ---- once + condition variables (QuickJS js_once/js_cond surface) ---- */

/* pthread_atfork: up to 32 handler triples, run by fork() in unistd.c through
   __crtl_atfork_hook. Registration is under no lock: it happens at library
   init in every real caller, before threads exist. ENOMEM past 32, as a
   failed allocation would give. feature-crtl-runtime-gaps-from-e2fsprogs-util-linux-dosfstools */
#define CRTL_ATFORK_MAX 32
static void (*crtl_af_prepare[CRTL_ATFORK_MAX])(void);
static void (*crtl_af_parent[CRTL_ATFORK_MAX])(void);
static void (*crtl_af_child[CRTL_ATFORK_MAX])(void);
static int crtl_af_count;
extern void (*__crtl_atfork_hook)(int phase);

static void crtl_atfork_run(int phase) {
  int i;
  if (phase == 0) {
    for (i = crtl_af_count - 1; i >= 0; i--)
      if (crtl_af_prepare[i]) crtl_af_prepare[i]();
  } else {
    for (i = 0; i < crtl_af_count; i++) {
      if (phase == 1 && crtl_af_parent[i]) crtl_af_parent[i]();
      if (phase == 2 && crtl_af_child[i]) crtl_af_child[i]();
    }
  }
}

int pthread_atfork(void (*prepare)(void), void (*parent)(void), void (*child)(void)) {
  if (crtl_af_count >= CRTL_ATFORK_MAX) return ENOMEM;
  crtl_af_prepare[crtl_af_count] = prepare;
  crtl_af_parent[crtl_af_count] = parent;
  crtl_af_child[crtl_af_count] = child;
  crtl_af_count++;
  __crtl_atfork_hook = crtl_atfork_run;
  return 0;
}

int pthread_once(pthread_once_t *guard, void (*init_routine)(void)) {
  __pxx_ponce(guard, init_routine);
  return 0;
}

int pthread_condattr_init(pthread_condattr_t *a)                { a->__clock = CLOCK_REALTIME; return 0; }
int pthread_condattr_destroy(pthread_condattr_t *a)             { (void)a; return 0; }
int pthread_condattr_setclock(pthread_condattr_t *a, int clk) {
  if (clk != CLOCK_REALTIME && clk != CLOCK_MONOTONIC) return EINVAL;
  a->__clock = clk;
  return 0;
}
int pthread_condattr_getclock(const pthread_condattr_t *a, int *clk) { *clk = a->__clock; return 0; }

int pthread_cond_init(pthread_cond_t *c, const pthread_condattr_t *attr) {
  __pxx_pcond_init(c);
  c->__clock = attr ? attr->__clock : CLOCK_REALTIME;
  return 0;
}
int pthread_cond_destroy(pthread_cond_t *c)   { (void)c; return 0; }  /* futex: no teardown */
int pthread_cond_signal(pthread_cond_t *c)    { __pxx_pcond_signal(c);    return 0; }
int pthread_cond_broadcast(pthread_cond_t *c) { __pxx_pcond_broadcast(c); return 0; }

/* The wait releases the futex word; a recursive mutex's owner and depth are
 * cleared for the duration (another thread will lock it) and restored after. */
/* A kernel (PI) mutex cannot go through the Pascal wait, which unlocks and
   relocks the plain futex way. The same steps are done here: snapshot the
   cond's sequence word (its first field, palsync's TCondVar.Seq), release,
   FUTEX_WAIT on the word (shared, as palsync's wake is), relock. */
static int crtl_kcond_wait(pthread_cond_t *c, pthread_mutex_t *m, const struct timespec *rel)
{
  int seq0 = *(volatile int *)c, count = m->__count, r = 0, lr;
  long w;
  m->__count = 1;
  crtl_kunlock(m);
  w = syscall(SYS_futex, (long)c, 0L /* FUTEX_WAIT */, (long)seq0, (long)rel, 0L, 0L);
  if (w < 0 && errno == ETIMEDOUT) r = ETIMEDOUT;
  lr = crtl_klock(m, 0);
  m->__count = count;
  return lr ? lr : r;
}

int pthread_cond_wait(pthread_cond_t *c, pthread_mutex_t *m) {
  long owner = m->__owner; int count = m->__count;
  if (m->__type & CRTL_MX_KERNEL) {
    int r;
    pthread_testcancel();
    r = crtl_kcond_wait(c, m, 0);
    pthread_testcancel();
    return r;
  }
  pthread_testcancel();                    /* a cancellation point */
  m->__owner = 0;
  __pxx_pcond_wait(c, m);
  m->__owner = owner; m->__count = count;
  pthread_testcancel();                    /* acted on with the mutex held, as glibc */
  return 0;
}

/* POSIX timedwait takes an ABSOLUTE deadline; palsync takes a relative
 * nanosecond budget. The deadline is on the cond's own clock: CLOCK_REALTIME
 * unless pthread_condattr_setclock chose another. It was always read as
 * MONOTONIC, which suits QuickJS (it sets CLOCK_MONOTONIC) and made every
 * default cond wait about 56 years for a realtime deadline -- sem_timedwait
 * and C11 cnd_timedwait never timed out. A deadline already in the past
 * degrades to a zero-budget wait (immediate ETIMEDOUT unless signalled). */
int pthread_cond_timedwait(pthread_cond_t *c, pthread_mutex_t *m,
                           const struct timespec *abstime) {
  struct timespec now;
  long long now_ns, ns;
  if (clock_gettime(c->__clock, &now) != 0) return EINVAL;
  now_ns = (long long)now.tv_sec * 1000000000LL + now.tv_nsec;
  ns = (long long)abstime->tv_sec * 1000000000LL
     + (long long)abstime->tv_nsec - now_ns;
  if (ns < 0) ns = 0;
  if (m->__type & CRTL_MX_KERNEL) {
    struct timespec rel;
    int r;
    rel.tv_sec = (long)(ns / 1000000000LL);
    rel.tv_nsec = (long)(ns % 1000000000LL);
    r = crtl_kcond_wait(c, m, &rel);
    pthread_testcancel();
    return r;
  }
  {
    long owner = m->__owner; int count = m->__count, r;
    m->__owner = 0;
    r = __pxx_pcond_timedwait(c, m, ns);
    m->__owner = owner; m->__count = count;
    pthread_testcancel();                  /* a cancellation point */
    return r;
  }
}

/* ---- identity ---- */

pthread_t pthread_self(void)                 { return (pthread_t)__pxx_pthread_self(); }
int pthread_equal(pthread_t a, pthread_t b)  { return a == b; }

/* ---- create / join (tid -> handle registry) ---- */

/* The registry grows in chunks of PXX_THR_CHUNK slots, up to PXX_THR_CHUNKS
   chunks (16384 threads). It was ONE fixed array of 64, so the 65th live
   thread got EAGAIN (Rainyday's proctabletest runs 300). A slot's address
   is handed to the PAL and the trampoline, so slots never move: chunks are
   allocated once, under the registry lock, and never freed. The first is
   static, so a program with up to 64 threads allocates nothing, as before.
   pxx_thr_n is published after the chunk pointer, so a reader that loops
   to it without the lock only sees allocated chunks.
   bug-crtl-pthread-create-refuses-the-65th-live-thread */
#define PXX_THR_CHUNK  64
#define PXX_THR_CHUNKS 256
#define PXX_HANDLE_BYTES 128         /* TThreadHandle is 64B since the pthread route added PthreadId/EntryFn/EntryArg and StartWord (was 32B); slack for safety. If it ever outgrows this the C side silently scribbles past the slot -- grow this with the record. */

struct pxx_thr_slot {
  long long      tid;                /* > 0 when live */
  int            used;
  int            detached;           /* pthread_detach: nobody will join; the
                                        slot is reclaimed once the thread exits */
  unsigned char  h[PXX_HANDLE_BYTES];
  void        *(*start)(void *);     /* the caller's start routine and arg, */
  void          *arg;                /* run by pxx_thr_trampoline, which    */
  void          *ret;                /* keeps the return value for join     */
  jmp_buf        exit_jb;            /* pthread_exit's way back to it       */
  void          *elftls;             /* this thread's ELF TLS block, or 0   */
  volatile int   cancel_pending;     /* pthread_cancel was called           */
  volatile int   cancel_state;       /* PTHREAD_CANCEL_ENABLE / DISABLE     */
  volatile int   cancel_type;        /* PTHREAD_CANCEL_DEFERRED / ASYNC     */
};
static struct pxx_thr_slot pxx_thr_chunk0[PXX_THR_CHUNK];
static struct pxx_thr_slot *pxx_thr_chunks[PXX_THR_CHUNKS] = { pxx_thr_chunk0 };
static volatile int pxx_thr_n = PXX_THR_CHUNK;           /* slots usable */
#define pxx_thr_reg_at(i) (pxx_thr_chunks[(i) / PXX_THR_CHUNK][(i) % PXX_THR_CHUNK])

/* One more chunk, with the registry lock held; the index of its first slot,
   or -1 when the table is full or there is no memory. */
static int pxx_thr_grow(void) {
  int c = pxx_thr_n / PXX_THR_CHUNK;
  struct pxx_thr_slot *blk;
  if (c >= PXX_THR_CHUNKS) return -1;
  blk = (struct pxx_thr_slot *)calloc(PXX_THR_CHUNK, sizeof *blk);
  if (!blk) return -1;
  pxx_thr_chunks[c] = blk;
  __sync_synchronize();
  pxx_thr_n = (c + 1) * PXX_THR_CHUNK;
  return c * PXX_THR_CHUNK;
}
static pthread_mutex_t pxx_thr_reg_lock = PTHREAD_MUTEX_INITIALIZER;

/* The thread the PAL spawns runs THIS, not the caller's routine directly: the
 * PAL discards the entry's return value, and POSIX hands it to pthread_join.
 * The slot stays owned by this thread until join frees it, so the store needs
 * no lock; join reads it only after __pxx_pthread_join has seen the thread
 * exit. */
/* ---- thread-specific data ----
 * A key's values live in a __thread array, so every thread has its own and a
 * get is one load. Destructors run when a crtl thread ends, by return or by
 * pthread_exit, up to PTHREAD_DESTRUCTOR_ITERATIONS rounds as POSIX says. */
static void (*pxx_key_dtor[PTHREAD_KEYS_MAX])(void *);
static unsigned char pxx_key_used[PTHREAD_KEYS_MAX];
static __thread void *pxx_key_val[PTHREAD_KEYS_MAX];
static pthread_mutex_t pxx_key_lock = PTHREAD_MUTEX_INITIALIZER;

int pthread_key_create(pthread_key_t *k, void (*destructor)(void *)) {
  int i;
  __pxx_pmutex_lock(&pxx_key_lock);
  for (i = 0; i < PTHREAD_KEYS_MAX; i++)
    if (!pxx_key_used[i]) {
      pxx_key_used[i] = 1;
      pxx_key_dtor[i] = destructor;
      __pxx_pmutex_unlock(&pxx_key_lock);
      pxx_key_val[i] = 0;
      *k = (pthread_key_t)i;
      return 0;
    }
  __pxx_pmutex_unlock(&pxx_key_lock);
  return 11;                                              /* EAGAIN */
}

int pthread_key_delete(pthread_key_t k) {
  if (k >= PTHREAD_KEYS_MAX || !pxx_key_used[k]) return 22;   /* EINVAL */
  __pxx_pmutex_lock(&pxx_key_lock);
  pxx_key_used[k] = 0;
  pxx_key_dtor[k] = 0;
  __pxx_pmutex_unlock(&pxx_key_lock);
  return 0;
}

void *pthread_getspecific(pthread_key_t k) {
  return k < PTHREAD_KEYS_MAX ? pxx_key_val[k] : 0;
}

int pthread_setspecific(pthread_key_t k, const void *v) {
  if (k >= PTHREAD_KEYS_MAX || !pxx_key_used[k]) return 22;   /* EINVAL */
  pxx_key_val[k] = (void *)v;
  return 0;
}

static void pxx_key_run_dtors(void) {
  int round, i, again;
  for (round = 0; round < PTHREAD_DESTRUCTOR_ITERATIONS; round++) {
    again = 0;
    for (i = 0; i < PTHREAD_KEYS_MAX; i++) {
      void *v = pxx_key_val[i];
      void (*d)(void *) = pxx_key_dtor[i];
      if (v && d && pxx_key_used[i]) {
        pxx_key_val[i] = 0;
        d(v);
        again = 1;
      }
    }
    if (!again) break;
  }
}

/* ---- spin locks: one int word ---- */
int pthread_spin_init(pthread_spinlock_t *l, int pshared) { (void)pshared; *l = 0; return 0; }
int pthread_spin_destroy(pthread_spinlock_t *l) { (void)l; return 0; }
int pthread_spin_lock(pthread_spinlock_t *l) {
  while (__sync_lock_test_and_set((int *)l, 1))
    while (*l) { }
  return 0;
}
int pthread_spin_trylock(pthread_spinlock_t *l) {
  return __sync_lock_test_and_set((int *)l, 1) ? 16 : 0;   /* EBUSY */
}
int pthread_spin_unlock(pthread_spinlock_t *l) { __sync_lock_release((int *)l); return 0; }

/* ---- attributes: the detach state is used, the stack size is kept ---- */
int pthread_attr_init(pthread_attr_t *a) {
  memset(a, 0, sizeof *a);
  a->__stacksize = 8UL * 1024 * 1024;
  return 0;
}
int pthread_attr_destroy(pthread_attr_t *a) { (void)a; return 0; }
int pthread_attr_setdetachstate(pthread_attr_t *a, int st) {
  if (st != PTHREAD_CREATE_JOINABLE && st != PTHREAD_CREATE_DETACHED) return 22;
  a->__detach = st;
  return 0;
}
int pthread_attr_getdetachstate(const pthread_attr_t *a, int *st) { *st = a->__detach; return 0; }
int pthread_attr_setscope(pthread_attr_t *a, int scope) {
  (void)a;
  if (scope == PTHREAD_SCOPE_SYSTEM) return 0;
  return scope == PTHREAD_SCOPE_PROCESS ? 95 /* ENOTSUP */ : 22;
}
int pthread_attr_getscope(const pthread_attr_t *a, int *scope) { (void)a; *scope = PTHREAD_SCOPE_SYSTEM; return 0; }
int pthread_attr_setstacksize(pthread_attr_t *a, unsigned long size) {
  if (size < PTHREAD_STACK_MIN) return 22;
  a->__stacksize = size;
  return 0;
}
int pthread_attr_getstacksize(const pthread_attr_t *a, unsigned long *size) {
  *size = a->__stacksize;
  return 0;
}

/* Thread names, as glibc keeps them: in the kernel (the thread's comm, 15
   bytes and a NUL). The calling thread uses prctl. Another thread uses
   /proc/self/task/<tid>/comm, and a pthread_t here IS the tid. They were stubs
   that kept nothing (Rainyday's threadnametest read back '').
   umbrella-rainyday-user-unit-tests-built-by-pxx */
static int pxx_thr_comm_path(pthread_t t, char *p)
{
  static const char pre[] = "/proc/self/task/";
  char d[24];
  int n = 0, k = 0;
  unsigned long long v = (unsigned long long)t;
  do { d[n++] = (char)('0' + v % 10); v /= 10; } while (v);
  for (; pre[k]; k++) p[k] = pre[k];
  while (n) p[k++] = d[--n];
  p[k++] = '/'; p[k++] = 'c'; p[k++] = 'o'; p[k++] = 'm'; p[k++] = 'm'; p[k] = 0;
  return k;
}

int pthread_setname_np(pthread_t t, const char *name) {
  char path[64];
  int fd, len = 0;
  long w;
  while (name[len]) len++;
  if (len > 15) return ERANGE;
  if (t == pthread_self())
    return prctl(PR_SET_NAME, (unsigned long)name, 0UL, 0UL, 0UL) == 0 ? 0 : errno;
  pxx_thr_comm_path(t, path);
  fd = open(path, O_WRONLY | O_CLOEXEC);
  if (fd < 0) return errno;
  w = write(fd, name, (unsigned long)len);
  close(fd);
  return w == len ? 0 : errno;
}

int pthread_getname_np(pthread_t t, char *name, unsigned long len) {
  char path[64], buf[17];
  int fd;
  long r;
  unsigned long i;
  if (len < 16) return ERANGE;
  if (t == pthread_self()) {
    buf[16] = 0;
    if (prctl(PR_GET_NAME, (unsigned long)buf, 0UL, 0UL, 0UL) != 0) return errno;
    for (i = 0; buf[i]; i++) name[i] = buf[i];
    name[i] = 0;
    return 0;
  }
  pxx_thr_comm_path(t, path);
  fd = open(path, O_RDONLY | O_CLOEXEC);
  if (fd < 0) return errno;
  r = read(fd, buf, 16);
  close(fd);
  if (r < 0) return errno;
  if (r > 0 && buf[r - 1] == '\n') r--;
  for (i = 0; i < (unsigned long)r; i++) name[i] = buf[i];
  name[r] = 0;
  return 0;
}

/* The running crtl thread's slot, for pthread_exit; 0 on the main thread and
 * on threads crtl did not start. */
static __thread struct pxx_thr_slot *pxx_thr_cur;

/* ---- ELF thread-local storage (x86-64) ----
 * A `__thread` in an object compiled with --system-libs is real ELF TLS,
 * reached through fs. When pxx --link links such an object, it lays the
 * `.tdata` inputs out as a TLS template, gives the MAIN thread a block in the
 * entry stub, and defines these four symbols. Every other thread is started
 * here, so its block is made here: allocated by the creator (a failure is
 * pthread_create's EAGAIN, not a crash in the new thread), filled and
 * installed by the thread itself, as the first thing it does, before any
 * code that could touch a thread-local. Variant II, as ld and glibc lay it
 * out: the image at the start, the thread pointer `memsz` (already rounded up
 * to `align`) above it, and the pointer's first word pointing at itself.
 * The references are WEAK: with no template, or in a gcc link where libc owns
 * fs, all four are 0 and nothing here runs. pxx's own thread block is in gs,
 * so it is not touched. feature-a-pxx-link-has-no-elf-tls */
#if defined(__x86_64__) && defined(SYS_arch_prctl)
extern char __pxx_tls_image[] __attribute__((weak));
extern char __pxx_tls_filesz[] __attribute__((weak));
extern char __pxx_tls_memsz[] __attribute__((weak));
extern char __pxx_tls_align[] __attribute__((weak));
#define PXX_TLS_TCB 64   /* bytes at the thread pointer, as pxx --link's entry stub keeps */

static unsigned long pxx_elftls_align(void) {
  unsigned long al = (unsigned long)__pxx_tls_align;
  return al < 16 ? 16 : al;
}

/* The block a new thread needs, or 0 when the program has no template. */
static void *pxx_elftls_alloc(int *failed) {
  char *img = __pxx_tls_image;
  void *blk;
  *failed = 0;
  if (!img) return 0;
  blk = malloc((unsigned long)__pxx_tls_memsz + PXX_TLS_TCB + pxx_elftls_align());
  if (!blk) *failed = 1;
  return blk;
}

static void pxx_elftls_install(void *blk) {
  unsigned long al = pxx_elftls_align();
  unsigned long msz = (unsigned long)__pxx_tls_memsz;
  char *base, *tp;
  if (!blk) return;
  base = (char *)(((unsigned long)blk + al - 1) & ~(al - 1));
  memset(base, 0, msz + PXX_TLS_TCB);
  memcpy(base, __pxx_tls_image, (unsigned long)__pxx_tls_filesz);
  tp = base + msz;
  *(char **)tp = tp;
  syscall(SYS_arch_prctl, 0x1002 /* ARCH_SET_FS */, tp);
}
#else
static void *pxx_elftls_alloc(int *failed) { *failed = 0; return 0; }
static void pxx_elftls_install(void *blk) { (void)blk; }
#endif

static void *pxx_thr_trampoline(void *p) {
  struct pxx_thr_slot *s = (struct pxx_thr_slot *)p;
  pxx_elftls_install(s->elftls);
  pxx_thr_cur = s;
  crtl_robust_register();
  /* A C thread starts with NO alternate signal stack, as under glibc
     (Rainyday's altstacktest: "thread has none"). The runtime's thread start
     registers one for Pascal's stack-overflow report; a C program's worker
     dies of an overflow with SIGSEGV instead, which is what glibc gives it.
     bug-a-the-signal-runtime-owns-the-alternate-stack-a-c-program-sets */
  {
    stack_t none;
    memset(&none, 0, sizeof none);
    none.ss_flags = SS_DISABLE;
    sigaltstack(&none, 0);
  }
  if (setjmp(s->exit_jb) == 0)
    s->ret = s->start(s->arg);
  pxx_key_run_dtors();
  /* nothing reads a thread-local after this, and the block is the thread's
     own: the slot outlives it (join reads ret), the block need not */
  free(s->elftls);
  s->elftls = 0;
  return s->ret;
}

/* pthread_exit unwinds to the trampoline, which runs the key destructors and
 * returns the value to the PAL as if start had returned it. On the main thread
 * the process ends once every other crtl thread has ended, as glibc's does. */
void pthread_exit(void *retval) {
  struct pxx_thr_slot *s = pxx_thr_cur;
  int i;
  if (s) {
    s->ret = retval;
    longjmp(s->exit_jb, 1);
  }
  pxx_key_run_dtors();
  for (i = 0; i < pxx_thr_n; i++)
    if (pxx_thr_reg_at(i).used)
      while (!__pxx_pthread_exited(pxx_thr_reg_at(i).h)) sched_yield();
  exit(0);
}

/* A detached thread's slot holds its handle, and the kernel writes that handle
 * at thread exit, so the slot cannot be freed at detach time. It is freed here,
 * once the thread has exited: the join then returns at once and releases the
 * stack. Called with the registry lock held, from create (so a program that
 * detaches every thread never runs out of slots) and from detach. */
static void pxx_thr_reap_detached(void) {
  int i;
  for (i = 0; i < pxx_thr_n; i++) {
    if (pxx_thr_reg_at(i).used && pxx_thr_reg_at(i).detached && __pxx_pthread_exited(pxx_thr_reg_at(i).h)) {
      __pxx_pthread_join(pxx_thr_reg_at(i).h);
      pxx_thr_reg_at(i).used = 0;
      pxx_thr_reg_at(i).detached = 0;
      pxx_thr_reg_at(i).tid = 0;
    }
  }
}

int pthread_create(pthread_t *t, const pthread_attr_t *attr,
                   void *(*start)(void *), void *arg) {
  int i, slot = -1, tlsfail;
  long long tid;
  void *elftls = pxx_elftls_alloc(&tlsfail);

  if (tlsfail) return 11;                                               /* EAGAIN */

  __pxx_pmutex_lock(&pxx_thr_reg_lock);
  pxx_thr_reap_detached();
  for (i = 0; i < pxx_thr_n; i++) {
    if (!pxx_thr_reg_at(i).used) { slot = i; pxx_thr_reg_at(i).used = 1; break; }
  }
  if (slot < 0 && (slot = pxx_thr_grow()) >= 0) pxx_thr_reg_at(slot).used = 1;
  if (slot < 0) { __pxx_pmutex_unlock(&pxx_thr_reg_lock); free(elftls); return 11; }  /* EAGAIN */

  /* Spawn under the registry lock: PalThreadCreate fills the handle bytes and
     returns the child tid. Serialising spawns is fine for test-scale fan-out. */
  pxx_thr_reg_at(slot).detached = attr && attr->__detach == PTHREAD_CREATE_DETACHED;
  pxx_thr_reg_at(slot).start = start;
  pxx_thr_reg_at(slot).arg   = arg;
  pxx_thr_reg_at(slot).ret   = 0;
  pxx_thr_reg_at(slot).elftls = elftls;
  pxx_thr_reg_at(slot).cancel_pending = 0;
  pxx_thr_reg_at(slot).cancel_state = PTHREAD_CANCEL_ENABLE;
  pxx_thr_reg_at(slot).cancel_type = PTHREAD_CANCEL_DEFERRED;
  tid = __pxx_pthread_create(pxx_thr_reg_at(slot).h, pxx_thr_trampoline, &pxx_thr_reg_at(slot));
  if (tid <= 0) {
    pxx_thr_reg_at(slot).used = 0;
    pxx_thr_reg_at(slot).elftls = 0;
    free(elftls);
    __pxx_pmutex_unlock(&pxx_thr_reg_lock);
    return 11;                                                          /* EAGAIN */
  }
  pxx_thr_reg_at(slot).tid = tid;
  __pxx_pmutex_unlock(&pxx_thr_reg_lock);

  if (t) *t = (pthread_t)tid;
  return 0;
}

int pthread_join(pthread_t t, void **retval) {
  int i, slot = -1;
  pthread_testcancel();                    /* a cancellation point */
  __pxx_pmutex_lock(&pxx_thr_reg_lock);
  for (i = 0; i < pxx_thr_n; i++) {
    if (pxx_thr_reg_at(i).used && pxx_thr_reg_at(i).tid == (long long)t) { slot = i; break; }
  }
  __pxx_pmutex_unlock(&pxx_thr_reg_lock);
  if (slot < 0) return 3;                  /* ESRCH */
  if (pxx_thr_reg_at(slot).detached) return 22;  /* EINVAL: not joinable */

  __pxx_pthread_join(pxx_thr_reg_at(slot).h); /* blocks on the child-tid futex */
  if (retval) *retval = pxx_thr_reg_at(slot).ret;

  __pxx_pmutex_lock(&pxx_thr_reg_lock);
  pxx_thr_reg_at(slot).used = 0;
  pxx_thr_reg_at(slot).tid  = 0;
  __pxx_pmutex_unlock(&pxx_thr_reg_lock);
  return 0;
}

/* ---- cancellation ----
 * The pending flag, state and type live in the thread's slot, so pthread_cancel
 * on another thread can read the type and set the flag. Acting on a cancel is
 * pthread_exit(PTHREAD_CANCELED): the trampoline runs the key destructors and
 * join sees PTHREAD_CANCELED. Asynchronous cancellation sends PXX_SIGCANCEL,
 * whose handler exits the thread from wherever it was -- as glibc's SIGCANCEL
 * does, and with the same rule that only async-cancel-safe code may run in
 * that mode. The handler is installed with SA_RESTART on the thread's own
 * stack (crtl sigaction honours both), so a deferred thread the signal can
 * never reach is not disturbed. feature-crtl-pthread-cancellation */
#define PXX_SIGCANCEL 32

static void pxx_cancel_now(struct pxx_thr_slot *s) {
  s->cancel_pending = 0;
  pthread_exit(PTHREAD_CANCELED);
}

static void pxx_cancel_handler(int sig) {
  struct pxx_thr_slot *s = pxx_thr_cur;
  (void)sig;
  if (s && s->cancel_pending && s->cancel_state == PTHREAD_CANCEL_ENABLE &&
      s->cancel_type == PTHREAD_CANCEL_ASYNCHRONOUS)
    pxx_cancel_now(s);
}

static volatile int pxx_cancel_installed;
static void pxx_cancel_install(void) {
  struct sigaction sa;
  if (pxx_cancel_installed) return;
  memset(&sa, 0, sizeof sa);
  sa.sa_handler = pxx_cancel_handler;
  sa.sa_flags = SA_RESTART;
  sigemptyset(&sa.sa_mask);
  sigaction(PXX_SIGCANCEL, &sa, 0);
  pxx_cancel_installed = 1;
}

void pthread_testcancel(void) {
  struct pxx_thr_slot *s = pxx_thr_cur;
  if (s && s->cancel_pending && s->cancel_state == PTHREAD_CANCEL_ENABLE)
    pxx_cancel_now(s);
}

int pthread_cancel(pthread_t t) {
  int i, slot = -1, async;
  __pxx_pmutex_lock(&pxx_thr_reg_lock);
  for (i = 0; i < pxx_thr_n; i++)
    if (pxx_thr_reg_at(i).used && pxx_thr_reg_at(i).tid == (long long)t) { slot = i; break; }
  if (slot >= 0) pxx_thr_reg_at(slot).cancel_pending = 1;
  async = slot >= 0 && pxx_thr_reg_at(slot).cancel_type == PTHREAD_CANCEL_ASYNCHRONOUS &&
          pxx_thr_reg_at(slot).cancel_state == PTHREAD_CANCEL_ENABLE &&
          !__pxx_pthread_exited(pxx_thr_reg_at(slot).h);
  __pxx_pmutex_unlock(&pxx_thr_reg_lock);
  if (slot < 0) return 3;                  /* ESRCH */
  if (async) {
    if ((long long)t == (long long)pthread_self()) pxx_cancel_now(&pxx_thr_reg_at(slot));
    pthread_kill(t, PXX_SIGCANCEL);
  }
  return 0;
}

int pthread_setcancelstate(int state, int *oldstate) {
  struct pxx_thr_slot *s = pxx_thr_cur;
  static __thread int main_state;          /* threads crtl did not start */
  if (state != PTHREAD_CANCEL_ENABLE && state != PTHREAD_CANCEL_DISABLE) return 22;
  if (!s) {
    if (oldstate) *oldstate = main_state;
    main_state = state;
    return 0;
  }
  if (oldstate) *oldstate = s->cancel_state;
  s->cancel_state = state;
  if (state == PTHREAD_CANCEL_ENABLE && s->cancel_type == PTHREAD_CANCEL_ASYNCHRONOUS &&
      s->cancel_pending)
    pxx_cancel_now(s);
  return 0;
}

int pthread_setcanceltype(int type, int *oldtype) {
  struct pxx_thr_slot *s = pxx_thr_cur;
  static __thread int main_type;
  if (type != PTHREAD_CANCEL_DEFERRED && type != PTHREAD_CANCEL_ASYNCHRONOUS) return 22;
  if (type == PTHREAD_CANCEL_ASYNCHRONOUS) pxx_cancel_install();
  if (!s) {
    if (oldtype) *oldtype = main_type;
    main_type = type;
    return 0;
  }
  if (oldtype) *oldtype = s->cancel_type;
  s->cancel_type = type;
  if (type == PTHREAD_CANCEL_ASYNCHRONOUS && s->cancel_state == PTHREAD_CANCEL_ENABLE &&
      s->cancel_pending)
    pxx_cancel_now(s);
  return 0;
}

/* crtl had no pthread_detach, so a C program that detaches its workers did not
 * compile ("call to undeclared function"; found 2026-09-25 by the thread leak
 * census). */
int pthread_detach(pthread_t t) {
  int i, found = 0;
  __pxx_pmutex_lock(&pxx_thr_reg_lock);
  for (i = 0; i < pxx_thr_n; i++) {
    if (pxx_thr_reg_at(i).used && !pxx_thr_reg_at(i).detached && pxx_thr_reg_at(i).tid == (long long)t) {
      pxx_thr_reg_at(i).detached = 1;
      found = 1;
      break;
    }
  }
  if (found) pxx_thr_reap_detached();   /* it may have exited already */
  __pxx_pmutex_unlock(&pxx_thr_reg_lock);
  return found ? 0 : 3;                  /* ESRCH */
}

/* pthread_getcpuclockid(3): ((~tid) << 3) | CPUCLOCK_PERTHREAD (4) |
   CPUCLOCK_SCHED (2), as glibc. umbrella-rainyday-user-unit-tests-built-by-pxx */
int pthread_getcpuclockid(pthread_t t, clockid_t *clk)
{
  *clk = (clockid_t)(((unsigned int)~(unsigned int)t << 3) | 6);
  return 0;
}

/* ---- SIGEV_THREAD timers: the thread half (see timer_create in time.c) ----
   One helper thread per timer blocks CRTL_TT_SIG and waits for it with
   sigwaitinfo. The kernel timer is SIGEV_THREAD_ID aimed at that thread,
   so only it is signalled, and it calls the function once per expiration
   (glibc starts a fresh thread per call; here they run one after another on
   the helper). timer_delete deletes the kernel timer, then stops the helper
   with a tgkill of the same signal. The signal is the kernel's last
   realtime one (64): crtl reserves none, so a program that sends 64 to the
   whole process while such a timer exists may wake a helper. That is a
   documented limit, not a guard.
   umbrella-rainyday-user-unit-tests-built-by-pxx */
#define CRTL_TT_SIG 64
struct crtl_tt {
  void        (*fn)(union sigval);
  union sigval  val;
  volatile int  tid;
  volatile int  stop;
  volatile int  used;
};
static struct crtl_tt crtl_tt_rec[256];
static pthread_mutex_t crtl_tt_lock = PTHREAD_MUTEX_INITIALIZER;
extern int __crtl_tt_kid[256];
extern int (*__crtl_tt_create_hook)(clockid_t clk, struct sigevent *sevp, int *slot);
extern void (*__crtl_tt_delete_hook)(int slot);

static void *crtl_tt_main(void *a)
{
  struct crtl_tt *r = (struct crtl_tt *)a;
  sigset_t set;
  siginfo_t si;
  sigset_t all;
  /* Every signal blocked but the setxid broadcast's, as glibc's helper: a
     process-directed signal may go to any thread that does not block it
     (Rainyday's kernel picks any; Linux prefers the main thread), and a
     handler run here would run behind the program's back (timertest's
     kill SI_USER). sigwaitinfo still takes CRTL_TT_SIG, which is blocked. */
  sigfillset(&all);
  sigdelset(&all, 63);   /* CRTL_SETXID_SIG, defined below */
  pthread_sigmask(SIG_BLOCK, &all, 0);
  sigemptyset(&set);
  sigaddset(&set, CRTL_TT_SIG);
  r->tid = (int)syscall(SYS_gettid);
  for (;;) {
    if (sigwaitinfo(&set, &si) != CRTL_TT_SIG) continue;
    if (r->stop) break;
    r->fn(r->val);
  }
  r->used = 0;
  return 0;
}

static int crtl_tt_create(clockid_t clk, struct sigevent *sev, int *slotp)
{
  struct sigevent k;
  struct crtl_tt *r = 0;
  pthread_t th;
  int i, kid = -1, e;
  __pxx_pmutex_lock(&crtl_tt_lock);
  for (i = 0; i < 256; i++)
    if (!crtl_tt_rec[i].used) { r = &crtl_tt_rec[i]; r->used = 1; break; }
  __pxx_pmutex_unlock(&crtl_tt_lock);
  if (!r) { errno = EAGAIN; return -1; }
  r->fn = sev->sigev_notify_function;
  r->val = sev->sigev_value;
  r->tid = 0;
  r->stop = 0;
  if (pthread_create(&th, (pthread_attr_t *)sev->sigev_notify_attributes, crtl_tt_main, r) != 0) {
    r->used = 0;
    errno = EAGAIN;
    return -1;
  }
  pthread_detach(th);
  while (!r->tid) sched_yield();
  memset(&k, 0, sizeof k);
  k.sigev_value.sival_ptr = r;
  k.sigev_signo = CRTL_TT_SIG;
  k.sigev_notify = SIGEV_THREAD_ID;
  k.sigev_notify_thread_id = r->tid;
  if (syscall(SYS_timer_create, (long)clk, (long)&k, (long)&kid) < 0) {
    e = errno;
    r->stop = 1;
    syscall(SYS_tgkill, (long)getpid(), (long)r->tid, (long)CRTL_TT_SIG);
    errno = e;
    return -1;
  }
  __crtl_tt_kid[i] = kid;
  *slotp = i;
  return 0;
}

static void crtl_tt_delete(int slot)
{
  struct crtl_tt *r = &crtl_tt_rec[slot];
  r->stop = 1;
  syscall(SYS_tgkill, (long)getpid(), (long)r->tid, (long)CRTL_TT_SIG);
}

/* ---- the setxid broadcast (see crtl_setxid in unistd.c) ----
   Every other thread crtl knows (the registry, plus the main thread when a
   worker calls) is sent CRTL_SETXID_SIG. Its handler repeats the call, then
   counts down. The caller waits for the count, bounded at two seconds so a
   thread that cannot take the signal never hangs it. One broadcast at a
   time, under the registry lock, which also keeps the list from changing
   underneath. A thread pxx made some other way (a Pascal TThread) is not
   in the registry and keeps its old credentials. */
#define CRTL_SETXID_SIG 63
extern long (*__crtl_setxid_hook)(long nr, long a, long b, long c);
static volatile long crtl_sx_nr, crtl_sx_a, crtl_sx_b, crtl_sx_c;
static volatile int crtl_sx_pending;
static int crtl_sx_installed;

static void crtl_sx_handler(int sig)
{
  int e = errno;
  (void)sig;
  syscall(crtl_sx_nr, crtl_sx_a, crtl_sx_b, crtl_sx_c, 0L, 0L, 0L);
  __sync_fetch_and_sub(&crtl_sx_pending, 1);
  errno = e;
}

static void crtl_sx_send(long pid, long tid)
{
  __sync_fetch_and_add(&crtl_sx_pending, 1);
  if (syscall(SYS_tgkill, pid, tid, (long)CRTL_SETXID_SIG) != 0)
    __sync_fetch_and_sub(&crtl_sx_pending, 1);
}

static long crtl_sx_broadcast(long nr, long a, long b, long c)
{
  long me = syscall(SYS_gettid), pid = (long)getpid();
  int i, spins;
  __pxx_pmutex_lock(&pxx_thr_reg_lock);
  if (!crtl_sx_installed) {
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = crtl_sx_handler;
    sa.sa_flags = SA_RESTART;
    sigaction(CRTL_SETXID_SIG, &sa, 0);
    crtl_sx_installed = 1;
  }
  crtl_sx_nr = nr; crtl_sx_a = a; crtl_sx_b = b; crtl_sx_c = c;
  crtl_sx_pending = 0;
  if (me != pid) crtl_sx_send(pid, pid);
  for (i = 0; i < pxx_thr_n; i++)
    if (pxx_thr_reg_at(i).used && pxx_thr_reg_at(i).tid > 0 &&
        pxx_thr_reg_at(i).tid != me && !__pxx_pthread_exited(pxx_thr_reg_at(i).h))
      crtl_sx_send(pid, (long)pxx_thr_reg_at(i).tid);
  for (spins = 0; crtl_sx_pending > 0 && spins < 2000; spins++)
    usleep(1000);
  __pxx_pmutex_unlock(&pxx_thr_reg_lock);
  return 0;
}

/* Once per process: every pxx C object carries this constructor, and the
   crtl state is one shared copy (__pxx_crtl_static). cmake links some 600
   such objects: each registered crtl_robust_register again, the 32
   pthread_atfork slots were gone before libuv's own registration, which
   got ENOMEM, and uv__signal_global_init aborted (cmake's first
   execute_process) */
static int crtl_tt_inited;
__attribute__((constructor)) static void crtl_tt_init(void)
{
  if (crtl_tt_inited) return;
  crtl_tt_inited = 1;
  __crtl_tt_create_hook = crtl_tt_create;
  __crtl_tt_delete_hook = crtl_tt_delete;
  __crtl_setxid_hook = crtl_sx_broadcast;
  crtl_robust_register();
  pthread_atfork(0, 0, crtl_robust_register);
}

int pthread_setaffinity_np(pthread_t thread, size_t cpusetsize, const cpu_set_t *cpuset)
{
  int saved = errno, r;
  if (sched_setaffinity((pid_t)thread, cpusetsize, cpuset) == 0) return 0;
  r = errno; errno = saved; return r;
}

int pthread_getaffinity_np(pthread_t thread, size_t cpusetsize, cpu_set_t *cpuset)
{
  int saved = errno, r;
  if (sched_getaffinity((pid_t)thread, cpusetsize, cpuset) == 0) return 0;
  r = errno; errno = saved; return r;
}

int pthread_barrierattr_init(pthread_barrierattr_t *a) { a->pshared = 0; return 0; }
int pthread_barrierattr_destroy(pthread_barrierattr_t *a) { (void)a; return 0; }

int pthread_barrier_init(pthread_barrier_t *b, const pthread_barrierattr_t *a, unsigned count)
{
  (void)a;
  if (count == 0) return EINVAL;
  pthread_mutex_init(&b->lock, 0);
  pthread_cond_init(&b->cond, 0);
  b->need = count; b->have = 0; b->round = 0;
  return 0;
}

/* the last one of a round may still be inside wait: taking the lock once
   lets it leave */
int pthread_barrier_destroy(pthread_barrier_t *b)
{
  pthread_mutex_lock(&b->lock);
  pthread_mutex_unlock(&b->lock);
  pthread_cond_destroy(&b->cond);
  pthread_mutex_destroy(&b->lock);
  return 0;
}

int pthread_barrier_wait(pthread_barrier_t *b)
{
  unsigned r;
  pthread_mutex_lock(&b->lock);
  if (++b->have == b->need) {
    b->have = 0;
    b->round++;
    pthread_cond_broadcast(&b->cond);
    pthread_mutex_unlock(&b->lock);
    return PTHREAD_BARRIER_SERIAL_THREAD;
  }
  r = b->round;
  while (r == b->round) pthread_cond_wait(&b->cond, &b->lock);
  pthread_mutex_unlock(&b->lock);
  return 0;
}
