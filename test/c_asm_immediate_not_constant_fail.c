/* An "i" asm operand must be an integer constant expression. A parameter of
   an always_inline function is one in gcc only because gcc inlines; pxx
   does not, so it is refused by name, not read as $0 (fi(3,4) gave 3).
   bug-c-asm-immediate-operand-that-is-not-a-constant-reads-0 */
static inline __attribute__((always_inline)) int fi(int x, const int n)
{
    __asm__("addl %1,%0" : "+r"(x) : "i"(n));
    return x;
}
int main(void) { return fi(3, 4) == 7 ? 0 : 1; }
