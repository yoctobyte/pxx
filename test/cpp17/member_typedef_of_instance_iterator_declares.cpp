// `Paths::const_iterator i = ...;` with Paths a member typedef of an instance
// whose type names the template's own parameter (ninja's
// `typedef ExternalStringHashMap<Node*>::Type Paths;`, Type being
// std::unordered_map<StringPiece, V>). The qualifier is dependent while
// parsing, and a dependent name without `typename` was taken for a value,
// so the declaration failed with "expected `;`". A name right after it
// cannot be an expression: it declares.
#include <stdio.h>
#include <unordered_map>
#include <map>

template <typename V> struct EH { typedef std::unordered_map<int, V> Type; };
template <typename V> struct EM { typedef std::map<int, V> Type; };

struct State {
  typedef EH<const char *>::Type Paths;
  typedef EM<int>::Type Ordered;
  Paths paths_;
  Ordered ord_;
  const char *look (int k) const;
  int sum () const;
};

const char *State::look (int k) const
{
  Paths::const_iterator i = paths_.find (k);
  return i == paths_.end () ? "-" : i->second;
}

int State::sum () const
{
  int s = 0;
  for (Ordered::const_iterator i = ord_.begin (); i != ord_.end (); ++i) s = s * 10 + i->second;
  return s;
}

template <typename T> int in_template (const T &m)
{
  typename EM<int>::Type::const_iterator i = m.begin ();
  return i->first;
}

int main ()
{
  State st;
  st.paths_[1] = "one";
  st.ord_[2] = 3;
  st.ord_[1] = 4;
  EM<int>::Type::size_type n = st.ord_.size ();
  printf ("%s %s %d %d %d\n", st.look (1), st.look (2), st.sum (), (int) n, in_template (st.ord_));
  return 0;
}
