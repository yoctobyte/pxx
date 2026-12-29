/* i386 --dce: a scalar local whose address is never taken lives in a free
   callee-saved register (ebx, esi, edi) when its accesses pay for the save
   and restore (more than 8 displacement bytes for one restore). What must
   hold: the value across calls, a byte local (only ebx has a byte form), a
   local next to one whose address escapes (that one stays in memory),
   several returns, and a loop. An object linked with
   a gcc -m32 main (c_i386_locals_live_in_registers_main.c). */

int rl_bump(int v);

static int peek(const int *p) { return *p + 1; }

int rl_loop(int n)
{
    int i, acc = 0, step = 3;
    for (i = 0; i < n; i++) {
        acc += step * i;
        acc = rl_bump(acc);
        if (acc > 100000) step = 1;
        if ((acc & 3) == (i & 3)) acc -= i;
        if (step > i) acc ^= step;
        acc += (acc >> 4) - (step << 1) + i;
        step++;
    }
    return acc + step + i;
}

int rl_bytes(const char *s)
{
    unsigned char c, last = 0;
    int count = 0;
    while ((c = (unsigned char)*s++) != 0) {
        if (c != last) count++;
        if (c == 'x') return -count;
        if (c == 'q' || c == 'z' || c == last + 1) count += c - 'a';
        if (c > 'b' && c < 'y') count -= c & 1;
        last = c;
        count = rl_bump(count) - 1;
    }
    return count * 1000 + last;
}

int rl_escape(int a)
{
    int kept = a * 7, seen = a + 1, other = 2;
    int r = peek(&seen);
    other += kept;
    other = rl_bump(other);
    r += other + kept;
    return r + seen;
}
