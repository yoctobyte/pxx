---
title: "crtl: robust, priority-inheritance and process-shared mutex attributes"
status: done
owner: claude-dupwt
prio: 45
area: crtl
created: 2026-12-04
found-by: rainyday futextest and misctest (UNITCC=pxx), claude-dupwt
---

crtl's pthread_mutexattr_t is one int (the type), and the API stops at
settype. Rainyday's futextest and misctest use:
- pthread_mutexattr_setprotocol(PTHREAD_PRIO_INHERIT) (with
  PTHREAD_PRIO_NONE/PROTECT);
- pthread_mutexattr_setrobust(PTHREAD_MUTEX_ROBUST) and
  pthread_mutex_consistent: a lock whose owner died returns EOWNERDEAD.
  This holds for a thread and for a process sharing the mutex in
  MAP_SHARED memory;
- pthread_mutexattr_setpshared(PTHREAD_PROCESS_SHARED).

Faking these would be wrong: "pi owner died" needs the kernel's robust
list (set_robust_list, FUTEX_OWNER_DIED in the futex word), and PI needs
FUTEX_LOCK_PI/UNLOCK_PI with the owner's tid in the word. glibc's
nptl/pthread_mutex_lock.c is the model. Each crtl thread registers a
robust list head at start, and a robust mutex keeps the tid in its word.

Also check that crtl's futex calls are not FUTEX_PRIVATE for a pshared
mutex.

## Done 2026-12-04 (claude-dupwt)

A mutex made with PTHREAD_PRIO_INHERIT or PTHREAD_MUTEX_ROBUST is the
kernel's PI futex (FUTEX_LOCK_PI/TRYLOCK_PI/UNLOCK_PI, private unless
PTHREAD_PROCESS_SHARED): __state holds the owner tid, __count the recursion
depth, __owner the robustness state (consistent / EOWNERDEAD returned /
not recoverable). A robust one is linked into its thread's robust list
through a node in the mutex's padding; set_robust_list is called at each
crtl thread's start, at load for the main thread, and in a fork child.
pthread_mutex_consistent, get/set protocol/robust/pshared, gettype. A cond
wait on such a mutex is done in C (palsync's steps with the PI unlock and
lock). Plain mutexes are unchanged.

Limits: ROBUST is ENOTSUP where the mutex has no glibc-sized padding (not
x86-64 or i386); PTHREAD_PRIO_PROTECT is ENOTSUP (glibc takes it).

Rainyday on the host: futextest ok; misctest's robust checks pass (its one
FAIL, FIONREAD, fails under gcc too).

Test: row c_robust26 (test/c_crtl_robust_pi_mutex.c) vs gcc and gcc -m32:
thread, process and fork-grandchild owner deaths, consistent, ENOTRECOVERABLE,
PI recursion, trylock EBUSY from another thread, over-unlock EPERM, cond
wait and timedwait on a PI mutex.
