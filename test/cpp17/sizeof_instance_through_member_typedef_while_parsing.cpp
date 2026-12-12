// sizeof (T) of a class template instance first met while parsing, through a
// member typedef of another instance (`M<Str<char>>::ci` names
// It<Pair<Str<char>, int>>, whose Node holds Buf<Pair<...>> with
// `unsigned char st[sizeof (T)]`). The constexpr evaluator lays the instance
// out on demand, but its member types were resolved (CxsPrepClass) only once
// sema ran: Pair's member `Str<char> a` was still a template-id, the layout
// failed, and st became `st[]`. std::map<std::string, V>::const_iterator
// named in a function body (ninja's state.cc, build_log.cc) gave a node of
// size 0 and the program died dividing by zero or with a segfault.
#include <stdio.h>
#include <map>
#include <string>

template <typename C> struct Str { C *p; long n; C buf[16]; };
template <typename A, typename B> struct Pair { A a; B b; };
template <typename T> struct Buf { unsigned char st[sizeof (T)]; T *p () { return (T *) (void *) st; } };
template <typename T> struct Node { int color; Buf<T> b; };
template <typename T> struct It { Node<T> *n; T &operator* () const { return *n->b.p (); } };
template <typename K> struct M { typedef It<Pair<K, int> > ci; Node<Pair<K, int> > *root; };

static int via_typedef (const M<Str<char> > &m) { M<Str<char> >::ci i; i.n = m.root; return (*i).b + (int) sizeof (*i.n); }

static int via_std (const std::map<std::string, int> &m, const char *k)
{
  std::map<std::string, int>::const_iterator i = m.find (k);
  return i == m.end () ? -1 : i->second;
}

int main ()
{
  M<Str<char> > m;
  Node<Pair<Str<char>, int> > nd;
  nd.b.p ()->b = 7;
  m.root = &nd;
  std::map<std::string, int> sm;
  sm["a"] = 3;
  sm["bb"] = 5;
  printf ("%d %d %d %d\n", via_typedef (m), via_std (sm, "a"), via_std (sm, "bb"), via_std (sm, "c"));
  return 0;
}
