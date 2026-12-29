/* i386, -mregparm=3 -mpreferred-stack-boundary=2: when every argument of a
   call is one word and all of them go in registers, there is no argument
   block. The arguments are evaluated left to right, each but the last
   pushed, the last moved to its register, the rest popped into eax/edx.
   What must hold: each argument's side effect, nested calls inside the
   arguments (with their own pushes), constants, a pointer, and the calls
   that still need a block (a 64-bit argument, four arguments) next to them.
   An object linked with a gcc -m32 main
   (c_i386_a_regparm_call_needs_no_argument_block_main.c). */

static int trace[8];

static int note(int v)          /* order-free: C leaves argument order open */
{
    trace[v] = v * 11;
    return v;
}

static int one(int a) { return a * 2 + 1; }
static int two(int a, int b) { return a * 10 + b; }
static int three(int a, int b, int c) { return a * 100 + b * 10 + c; }
static int four(int a, int b, int c, int d) { return three(a, b, c) * 10 + d; }
static long long wide(int a, long long b) { return b * a; }
static int deref(const int *p, int k) { return p[k]; }

int rp_run(int x)
{
    int arr[3] = {7, 8, 9};
    int r = 0;
    r += one(13);
    r += two(note(1), note(2));
    r += three(note(3), two(note(4), note(5)), note(6));
    r += four(1, 2, 3, x);
    r += deref(arr, 2);
    r += (int)(wide(3, 5000000000LL) >> 20);   /* a shift: gcc -mregparm=3 calls libgcc's division with registers */
    r += three(one(one(x)), -129, 300000);
    return r;
}

int rp_trace(int i)
{
    return trace[i];
}
