# The heap magazine of a thread that the host ends is not given back

- **Type:** feature (memory), run time
- **Opened:** 2027-01-01

A thread of ours gives its heap magazine back when it ends (9bacbc938e; before, up
to 133 KB each were lost). A thread that a linked
library made, and that our code never wrapped, gets a block and a magazine of its
own at its first `try` (x86-64, 2026-11-14;
[[bug-a-a-foreign-thread-shares-the-main-thread-s-heap-magazine]]). It ends in the
C library: nothing of ours runs then, and block and magazine stay. Not measured.

pxx2's suggestion: pthread_key_create with a destructor that drains the magazine,
set where the block is adopted.
