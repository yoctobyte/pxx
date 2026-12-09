/* An object-like macro whose replacement ends in a function-like macro's
   name, at the end of a line, with the arguments on the lines below: the
   arguments belong to that invocation (gcc's target.def:
   `#define DEFHOOK_UNDOC DEFHOOK`, then `DEFHOOK_UNDOC` / `(name, ...)`).
   The preprocessor left DEFHOOK unexpanded there, and the C parser quietly
   made a struct of the wrong size. Exit 42 when right. */
#define DEFHOOK(NAME, DOC, TYPE, PARAMS, INIT) TYPE (*NAME) PARAMS;
#define DEFHOOK_UNDOC DEFHOOK
#define DEFHOOK_TWO DEFHOOK_UNDOC

struct hooks {
DEFHOOK_UNDOC
(add,
 "",
 int, (int a, unsigned long b),
 0)
DEFHOOK_TWO
  (twice, "", int, (int a), 0)
};

static int add_impl(int a, unsigned long b) { return a + (int)b; }
static int twice_impl(int a) { return a * 2; }

int main(void)
{
  struct hooks h;
  if (sizeof(struct hooks) != 2 * sizeof(void (*)(void))) return 1;
  h.add = add_impl;
  h.twice = twice_impl;
  return h.add(h.twice(20), 2);
}
