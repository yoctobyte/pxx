// &C::f of an overloaded member function, picked by the target member
// pointer type: a parameter (gcc sym-exec-state.cc
// `add_binary_cond (arg1, arg2, &state::add_equal_cond)`), an initialized
// variable and an assignment.
#include <stdio.h>
struct value { int v; };
class state { public: int last = 0;
  typedef void (state::*binary_cond_func) (value *a, value *b);
  void add_equal_cond (value *a, value *b) { last = a->v == b->v ? 1 : 2; }
  bool add_equal_cond (int x, int y) { return add_binary_cond (x, y, &state::add_equal_cond); }
  void add_less_cond (value *a, value *b) { last = a->v < b->v ? 3 : 4; }
  int add_less_cond (int) { return 0; }
  bool add_binary_cond (int x, int y, binary_cond_func f) { value a{x}, b{y}; (this->*f) (&a, &b); return true; } };
int main () { state s; s.add_equal_cond (2, 2); int r1 = s.last; s.add_equal_cond (2, 3); int r2 = s.last;
  state::binary_cond_func g = &state::add_less_cond; value a{1}, b{2}; (s.*g) (&a, &b); int r3 = s.last;
  g = &state::add_equal_cond; (s.*g) (&a, &a); printf ("%d %d %d %d\n", r1, r2, r3, s.last); return 0; }
