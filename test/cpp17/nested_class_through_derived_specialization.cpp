// A class nested in a class template, named through a class that derives
// from a concrete specialization (`state::range`, state : list_head<decision>,
// gcc genrecog.cc), is the instance's nested class: the primary's stood in,
// so `r.start->s` was "member access on a non-class (T)", and constructing
// one was "no viable function".
#include <stdio.h>
template <typename T> struct list_head { T *first;
  struct range { range (T *); T *start, *end; }; };
template <typename T> list_head <T>::range::range (T *s) : start (s), end (s) {}
struct decision; struct state : list_head <decision> { int v; };
struct decision { state *s; int k; };
int g (state::range r) { return r.start->s->v + r.start->k; }
int main () { state st; st.v = 3; decision d; d.s = &st; d.k = 4; printf ("%d\n", g (state::range (&d))); return 0; }
