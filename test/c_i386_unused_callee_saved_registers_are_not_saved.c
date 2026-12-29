/* i386 under --dce: a body that never names ebx, esi or edi loses their
   stores in the prologue and their reloads in every epilogue; one that does
   keeps what it uses. A 32-bit `jmp`/`jcc` that reaches with a byte becomes
   the 2-byte form, and every branch inside the body is re-aimed after the
   bytes move. What must hold: the caller's ebx, esi and edi survive every
   call (an assembly harness checks them), and every result is gcc's.
   Bodies: plain arithmetic, early returns into the shared epilogue, a loop
   with short and long branches, 64-bit arithmetic (ebx), a struct copy
   (esi/edi), cpuid (ebx, written by the instruction), and an inline asm
   that only clobbers ebx. A -fno-pic object linked with a gcc -m32 main
   (_main.c) and harness (_check.S). */

struct blk { int w[9]; };

int cs_plain(int a)
{
    int b = a * 3 + 1;
    return b - (a >> 1);
}

int cs_returns(int a)
{
    if (a < 0)
        return -1;
    if (a == 0)
        return 100;
    if (a > 1000)
        return 1000;
    return a * 2;
}

int cs_loop(int n)
{
    int i, s = 0;
    for (i = 0; i < n; i++)
    {
        if (i % 3 == 0)
            continue;
        s += i;
        if (s > 100000)
            break;
        /* enough straight-line code to keep one branch long */
        s ^= (i << 3) + (i >> 2) + (s & 255) + (s | 7) + (i * 5) + (s - i) + (i ^ 77)
           + (s % 13) + (i % 11) + (s / 7) + (i / 3) + (s * 3) + (i + s) + (s & i);
        s &= 0xffff;
    }
    return s;
}

int cs_wide(int a)
{
    long long x = (long long)a * 1000003LL;
    long long y = x * x;
    return (int)(y >> 32) ^ (int)y;
}

static struct blk cs_src = {{1, 2, 3, 4, 5, 6, 7, 8, 9}};
static struct blk cs_dst;

int cs_copy(int a)
{
    struct blk t = cs_src;
    t.w[a & 7] += 40;
    cs_dst = t;
    return cs_dst.w[0] + cs_dst.w[a & 7] + cs_dst.w[8];
}

int cs_cpuid(int a)
{
    unsigned int ea = 0, eb, ec, ed;
    asm volatile("cpuid" : "+a"(ea), "=b"(eb), "=c"(ec), "=d"(ed));
    return a + (eb != 0);
}

int cs_clobber(int a)
{
    asm volatile("movl $0x5a5a5a5a, %%ebx" : : : "ebx");
    return a + 7;
}
