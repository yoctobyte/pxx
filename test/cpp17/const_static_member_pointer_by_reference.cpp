// A const static data member of pointer type is not folded to its value,
// and one of integral type bound to a const reference gets a temporary
// (gcc tree-ssa-threadedge.cc `m_blocks.safe_push (BB_MARKER)`, BB_MARKER
// `(basic_block) -1`: the C had `&((-1))`, IR_UNSUPPORTED).
#include <stdio.h>
struct blk { int i; };
template <typename T> struct vecp { T d[4]; int n = 0; void safe_push (const T &x) { d[n++] = x; } };
struct jt { static const blk *const MARK; static const int LIMIT = 7; static const long BIG; vecp<const blk *> v; vecp<int> w; vecp<long> x;
  void push () { v.safe_push (MARK); w.safe_push (LIMIT); x.safe_push (BIG); } };
const blk *const jt::MARK = (const blk *) -1;
const long jt::BIG = 1L << 40;
const int jt::LIMIT;
int main () { jt j; j.push (); printf ("%d %d %d %ld\n", j.v.d[0] == jt::MARK, j.v.d[0] == (const blk *) -1, j.w.d[0], j.x.d[0] >> 40); return 0; }
