/* tools/nodisx/ld -T test: a freestanding program, linked by test/nodisx_ld/script.lds. */
extern char __start_tab[], __stop_tab[], _etext[], marker[], provided[];
extern const char banner[];
extern char absval[];
static long sys3(long n, long a, long b, long c) { long r; __asm__ volatile("syscall" : "=a"(r) : "a"(n), "D"(a), "S"(b), "d"(c) : "rcx", "r11", "memory"); return r; }
__attribute__((section("tab"), used)) static const char t1[] = "AB";
long counter = 3;
static char buf[64];
long bssv;
void _start(void)
{
    int n = 0, i;
    for (i = 0; banner[i]; i++) buf[n++] = banner[i];
    buf[n++] = '0' + (int)(__stop_tab - __start_tab);
    buf[n++] = (_etext > (char *)_start) ? 'y' : 'n';
    buf[n++] = (marker == provided) ? 'y' : 'n';
    buf[n++] = '0' + (int)(long)absval;
    buf[n++] = '0' + (int)counter + (int)bssv;
    buf[n++] = '\n';
    sys3(1, 1, (long)buf, n);
    sys3(60, 0, 0, 0);
}
