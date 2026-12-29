/* A call through a function pointer held in a global, alone or as a
   struct field, is `call [glob]`: the pointer is the call's operand,
   after the regparm words are popped into their registers. A store to a
   global's field is `mov [glob+k], reg` or `mov [glob+k], imm`. Built with
   and without -mregparm=3; the gcc -m32 main is
   c_i386_a_call_through_a_global_pointer_is_one_operand_main.c. */

struct ops {
	int (*one)(int);
	int (*two)(int, int);
	int (*three)(int, int, int);
	void (*none)(void);
};

int calls;
static int add1(int a) { calls++; return a + 1; }
static int sub2(int a, int b) { calls++; return a - b; }
static int mix3(int a, int b, int c) { calls++; return a * 100 + b * 10 + c; }
static void tick(void) { calls += 10; }

struct ops ops = { add1, sub2, mix3, tick };
int (*single)(int) = add1;
void (*bare)(void) = tick;

int cg_run(int x)
{
	int r = ops.one(x);
	r += ops.two(r, 3);
	r += ops.three(1, 2, r & 7);
	ops.none();
	r += single(r);
	bare();
	return r;
}

int cg_swap(void)
{
	ops.one = single;
	single = (int (*)(int))0;
	return ops.one(40);
}

struct cfg { char a; short b; int c; unsigned char d[4]; } cfg;

int cg_set(int v)
{
	cfg.a = v;
	cfg.b = v * 2;
	cfg.c = v * 3;
	cfg.d[2] = v + 1;
	cfg.d[0] = 7;
	cfg.b += 0;
	cfg.c = cfg.c + 1;
	cfg.d[3] = 0xfe;
	return cfg.a + cfg.b + cfg.c + cfg.d[0] + cfg.d[2] + cfg.d[3];
}
