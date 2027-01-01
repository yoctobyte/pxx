# The heap magazine of a thread that the host ends is not given back

- **Type:** feature (memory), run time
- **Opened:** 2027-01-01

A thread of ours gives its heap magazine back when it ends (9bacbc938e; before, up
to 133 KB each were lost). A thread that C code made with pthread_create, and that
called into our code, ends in the C library: nothing of ours runs then, and the
magazine stays.

pxx2's suggestion: pthread_key_create with a destructor that drains the magazine,
set at the first use of the heap in a thread that is not ours.
