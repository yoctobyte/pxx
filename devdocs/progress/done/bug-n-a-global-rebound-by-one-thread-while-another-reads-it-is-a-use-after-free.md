---
summary: "--threadsafe: a global, class attribute or field that one thread rebinds while another reads it: the reader may retain an object that is already freed"
type: bug
track: N
prio: 45
status: done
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

## Fixed

commit PENDING-COMMIT. The first way out, on the syntax tree (`compiler/pyshare.inc`, called by
`CompileAST` with `--threadsafe` only): a read of such a slot becomes "get into a temporary of this
statement, under the slot's lock", a store "swap the temporary with the slot, drop the old value
afterwards". Globals, attributes of objects and classes, captured variables; by name (`setattr`,
`getattr`, `__dict__`) through `PyBoxByKind`/`PyStoreByKind`. A name or attribute that gets its
value once (and an attribute only stored once in `__init__`) is left as it was. The lock is taken
only once a thread has been started. A program without `--threadsafe` is the same, byte for byte.

Cost, in instructions, of a loop that does little but read and store attributes: +18% before the
first thread starts, +28% after.

Found on the way and fixed: `x[0]` on a value of unknown type, comparing two lists, `sorted(s)`,
`list(s)`, `str(d)` and `obj.__dict__` read a container without its lock; on i386 the sign of a
64-bit `div`/`mod` waited in one fixed byte, so threads gave each other wrong quotients (Pascal and
C too).

The same goes for imported modules, those of pxx's own library written in Python included.

## Log
- 2027-01-01 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
