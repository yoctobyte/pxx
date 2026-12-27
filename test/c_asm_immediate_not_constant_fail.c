/* An "i" asm operand must be an integer constant expression. A parameter of
   an always_inline function is one in gcc only because gcc inlines; pxx
   does not, so it is refused by name, not read as $0 (fi(3,4) gave 3).
   bug-c-asm-immediate-operand-that-is-not-a-constant-reads-0
   A call with a LITERAL argument now calls a copy with the literal in place
   (c_asm_immediate_specialised); a variable argument is still refused. */
static inline __attribute__((always_inline)) int fi(int x, const int n)
{
    __asm__("addl %1,%0" : "+r"(x) : "i"(n));
    return x;
}
int main(int argc, char **argv) { (void)argv; return fi(3, argc) == 4 ? 0 : 1; }
