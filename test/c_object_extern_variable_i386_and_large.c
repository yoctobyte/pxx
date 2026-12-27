/* An extern variable in an object for i386, or for x86-64 with
   -mcmodel=large, goes through an import slot whose relocation entry the
   emitter adds itself. The relocation tables had grown a column (CDRPc32,
   for PC-relative entries) that those two places did not grow, and the
   compiler crashed on the first extern past the table's size. --emit-obj;
   the row checks the relocation against x. */
extern int x;
int f(void) { return x; }
