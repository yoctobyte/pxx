---
summary: a thread that had installed its own TLS block crashed in the heap drain at its end
type: bug
prio: 70
track: A
status: done
---
8aae8e1621 gives back a thread's cached heap blocks when it ends. It read the
lists behind whatever block `__pxxTlsBase` named; a program that installs its own
block (arch_prctl, the fixed slots only) has other data there, which went to
FreeMem. HeapMagDrain now takes the block the runtime gave the thread and does
nothing when another is in place. Row: test_tls_base.

Left: PalThreadExit does not know the runtime's block and takes the one in place
for it when it lies above the caller's frame (the top of a cloned thread's
stack). A program that maps its own short block above that stack and then leaves
by PalThreadExit would still crash. Comparing with the block of the thread's
handle would be exact.
