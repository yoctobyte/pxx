/* i386 -m16: the object's code is the 32-bit code re-encoded as gas
   .code16gcc encodes it -- 0x66 on 32-bit operands, 0x67 on 32-bit
   addresses, a 16-bit operand's 0x66 dropped, near jumps rel16, calls
   rel32 behind 0x66. tools/m16cmp.py disassembles the -m16 object as
   i8086 and the plain one as i386 and wants the same instructions, with
   branch targets compared by instruction. Here: short and widened
   branches, an internal and an external call, a taken function address,
   absolute data, pointers, bytes and words, a struct copy, setcc, movzx. */
struct big { int w[12]; };
extern int ext_count(const char *s);
static unsigned short words[16];
static unsigned char bytes[16];
static struct big store;

static int pick(int k) { return k * 3 + 1; }
int (*m16_fp)(int) = pick;

int m16_sum(const unsigned char *p, int n)
{
    int s = 0, i;
    for (i = 0; i < n; i++)
        s += p[i] + (p[i] > 100);
    return s;
}

void m16_fill(struct big *b, int v)
{
    int i;
    for (i = 0; i < 12; i++) b->w[i] = v + i;
    store = *b;
    for (i = 0; i < 16; i++) { words[i] = (unsigned short)(v * i); bytes[i] = (unsigned char)i; }
}

int m16_long(int a, int b, int c)
{
    /* a body long enough that its branches need more than rel8 */
    int r = 0;
    if (a > 0) {
        r += a * b + c; r ^= a << 3; r += b * c - a; r |= c >> 2; r += a * 7 + b * 11;
        r ^= c * 13 + a; r += words[a & 15] + bytes[b & 15]; r -= c * a + 5; r ^= b << 5;
        r += a * b * c; r ^= r >> 7; r += words[(a + b) & 15] * 3; r -= bytes[c & 15];
        r += pick(a) + pick(b) + pick(c); r ^= m16_sum(bytes, 16); r += store.w[a % 12];
        r += ext_count("sixteen bits") + m16_fp(c);
    } else {
        r = -1;
    }
    return r + (a == b) + (b != c);
}
