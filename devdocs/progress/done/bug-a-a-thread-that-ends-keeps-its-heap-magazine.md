---
prio: 40
type: bug
track: A
status: done
---
# A thread that ends keeps the blocks in its heap magazine

x86-64, `--threadsafe`. Each thread has a stock of free blocks in its TLS
block (`HEAP_MAG_*` in defs.inc: 64 sizes, at most 8 blocks each). Nothing
empties it when the thread ends, so those blocks are lost. defs.inc says so
on purpose: at most 133 KB per thread, "so there is no drain to write".

It adds up in a program that starts a thread per piece of work. Measured on
2027-01-01, growth per thread that was started and joined:

| the thread | bytes |
|---|---|
| does nothing | 150 |
| builds and drops a list of 20 or 1000 ints | 1,085 |
| builds and drops a dict of 20 or 1000 ints | 2,084 |

The bound is the sizes used, not the work done.

Proposal: when a thread ends, take the magazine's guard
(`TLS_SLOT_HEAP_MAGBUSY`), unlink every list and `FreeMem` each block. With
the guard taken, `FreeMem` goes to the shared heap by itself, and it stays
taken: whatever the thread frees after that goes there too. The place is
palthread.pas, around the entry on both routes (clone and pthread) and in
`PalThreadExit`. The offsets should come from the compiler, with a define that
says the magazine exists: the pin builds lib/rtl as well and has no such
names.

## Log
- 2027-01-01 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.

## Done

`HeapMagDrain` (lib/rtl/palhostthread.pas) runs when a thread's body returns, on
the clone and the pthread route, and in PalThreadExit, before the block is
unmapped. It takes the magazine's guard and keeps it, so what it frees goes to
the shared heap under the lock. 1000 threads: 26 MB before, 0 after. What is
left: a thread that leaves by the host's pthread_exit, and the block itself
(8 KB) after PalThreadExit on the pthread route.
commit PENDING-COMMIT.
