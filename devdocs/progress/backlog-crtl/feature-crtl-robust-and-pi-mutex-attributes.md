---
title: "crtl: robust, priority-inheritance and process-shared mutex attributes"
status: backlog
owner: ""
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
