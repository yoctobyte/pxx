/* `*f() - *g()` with f, g returning T**: a pointer difference, in
   elements. The stride of a dereferenced call fell to the 1-byte default,
   so the difference came out in bytes (libstdc++'s iterator difference
   `__lhs.base() - __rhs.base()` reaches the C as exactly this, and every
   growing std::vector wrote past its new buffer). gcc: exit 42.
   bug-c-pointer-difference-of-dereferenced-calls-is-in-bytes */
struct rec { int a, b, c; };
static int arr[8];
static int *pa = arr + 5, *pb = arr + 2;
static struct rec recs[4];
static struct rec *ra = recs + 3, *rb = recs;
static int ***ppp_target;
static int **qq[3];
static int **fa(void) { return &pa; }
static int **fb(void) { return &pb; }
static struct rec **ga(void) { return &ra; }
static struct rec **gb(void) { return &rb; }
static int ***h(void) { return ppp_target; }
int main(void) {
  long d1 = *fa() - *fb();            /* 3 */
  long d2 = (*fa()) - arr;            /* 5 */
  long d3 = *ga() - *gb();            /* 3 records */
  int *p = *fa() + 1;                 /* arr + 6 */
  ppp_target = &qq[0];
  long d4 = (*h() + 2) - *h();        /* 2 pointers */
  if (d1 != 3) return 1;
  if (d2 != 5) return 2;
  if (d3 != 3) return 3;
  if (p != arr + 6) return 4;
  if (d4 != 2) return 5;
  return 42;
}
