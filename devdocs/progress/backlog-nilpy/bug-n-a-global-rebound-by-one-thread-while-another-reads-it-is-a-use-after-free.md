---
summary: "--threadsafe: a global, class attribute or field that one thread rebinds while another reads it: the reader may retain an object that is already freed"
type: bug
track: N
prio: 45
status: backlog
---

# A global rebound by one thread while another reads it is a use after free

```python
def f(i):
    global big
    for j in range(5000):
        big = [j, str(j)]; x = big; assert len(x) == 2
# in 4 threads: AssertionError in every run; CPython: none
```

The reader loads the pointer and then raises its count; between the two another
thread can store a new value and release the old one to zero. Lists, dicts and
deques themselves are locked since feature-nilpy-threadsafe-containers, and so
are the tables of the runtime (weakrefs, `re` cache, `lru_cache`). What is left
is the plain slot: a global, a class attribute, an instance field, a captured
variable. A program that takes a lock around the shared variable is right.

Ways out, none measured yet:

- a spinlock word per hashed slot address around "load + retain" and "swap" of
  slots that are visible to more than one thread (globals, fields; locals are
  not), only when `PyThreadsOn`;
- deferred release: a value that a store displaces from such a slot is released
  only after every thread passed a safe point.

Both touch the inline refcount code of `ir_codegen.inc`, which is shared with
Pascal; Pascal programs do not ask for this (FPC does not promise it either), so
the switch must stay on the Nil Python side. Measure the cost first: field reads
are the hottest path there is.
