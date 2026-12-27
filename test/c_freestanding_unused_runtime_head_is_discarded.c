/* With function sections every routine is a section of its own, and
   what stays in .text is pxx's fixed runtime stubs (exit by syscall,
   refcount and string thunks), 1.2 KiB that a C object like this one
   never calls. Merged with gcc's .text in Linux's vmlinux.o, objtool
   decoded them and stopped at their calls between each other
   ("unannotated intra-function call"). Unreferenced, they are now
   .discard.pxx.head: allocated, not code. The row reads the section
   names and flags; the call still links and runs. --emit-obj. */
int add_one(int x) { return x + 1; }
int twice(int x) { return add_one(x) + add_one(x) - 2; }
