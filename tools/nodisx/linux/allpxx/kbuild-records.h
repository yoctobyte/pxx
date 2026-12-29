/* kcc.py's stand-in for Linux's include/linux/kbuild.h, included first when
   pxx compiles asm-offsets.c or bounds.c for kbuild's `cc -S`. The guard is
   kbuild.h's, so the kernel's own copy is then skipped. Each record is the
   text gcc's assembly would carry (->NAME $VALUE EXPR, -> alone, ->#text),
   put in the object as \001 TEXT \0 so kcc.py can find it again.
   goal-linux-compiled-entirely-by-pxx */
#ifndef __LINUX_KBUILD_H
#define __LINUX_KBUILD_H
#define DEFINE(sym, val) asm volatile(".asciz \"\\001->" #sym " %0 " #val "\"" : : "i" (val))
#define BLANK() asm volatile(".asciz \"\\001->\"")
#define OFFSET(sym, str, mem) DEFINE(sym, offsetof(struct str, mem))
#define COMMENT(x) asm volatile(".asciz \"\\001->#" x "\"")
#endif
