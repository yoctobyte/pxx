/* `*pp = f` where pp points two levels away from a callable: a pointer to
   a pointer to a function pointer, a variable or a function's result
   (libstdc++'s _Any_data::_M_access<F *> for a function-pointer F, lowered
   to `(*_M_access (&dest)) = _M_get_pointer (&src);`). It kept the call
   signature, the deref was taken for the no-op one of a function pointer,
   and the store went to the call (IR_UNSUPPORTED kind 8). The two-star
   shapes still call through. Returns 42. */
struct S { int a; };
static int add(struct S *s, float f) { return s->a + (int)f; }
static int (*hp)(struct S *, float) = add;
static int (**slot)(struct S *, float);
static int (***acc(void *d))(struct S *, float) { return (int (***)(struct S *, float))d; }
static int (**get(void))(struct S *, float) { return &hp; }
int main(void) {
  struct S s = { 30 };
  int (**p2)(struct S *, float);
  int (***p3)(struct S *, float) = &slot;
  ((*acc(&slot))) = get();          /* slot = &hp */
  if (slot != &hp) return 1;
  slot = 0;
  (*p3) = get();
  if (slot != &hp) return 2;
  p2 = *p3;
  return (*p2)(&s, 2.5f) + (*get())(&s, 10.0f) - 30;   /* 32 + 40 - 30 */
}
