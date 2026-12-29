/* A call to Linux's static call trampoline __SCT__<name> (static_call(name)
   expands to `(&__SCT__name)(args)`) is `call rel32; nop` in an object, the
   call opcode first: the kernel validates and patches the five bytes at the
   site objtool records. Any other function of another object keeps
   `addr32 call rel32`. */
extern void __SCT__tick(int);
extern void other(int);
void tick_then_other(int x) { (&__SCT__tick)(x); other(x); }
