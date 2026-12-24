/* aarch64 code that runs before it is relocated (Rainyday's EFI stub, at the
   firmware's address) may use PC-relative addresses only: a string literal
   is adrp + add, an external call a plain bl (CALL26), a global adrp + add.
   No R_AARCH64_ABS64 in the code's relocations. */
void say(const char *s);
extern int counter;
static const char *last;
void hello(int n)
{
    last = "hello from before relocation";
    say(last);
    say(n ? "n" : "zero");
    counter += n;
}
