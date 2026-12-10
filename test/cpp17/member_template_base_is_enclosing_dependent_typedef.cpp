// A member class template of a class template (std::_Rb_tree<...>::
// _Rb_tree_impl<_Key_compare>) whose base is the enclosing template's
// dependent member typedef (_Header_t): its instance took the pattern's
// member template, so the base stayed dependent and _M_header was missing.
// std::set now runs.
#include <set>
#include <stdio.h>
#include <vector>
struct hdr { int _M_header = 7; int _M_count = 0; };
template <typename V, typename P> struct nt;
template <typename V> struct nt<V, V *> { typedef hdr _Header_t; };
template <typename A> struct at { typedef typename A::pointer pointer; };
template <typename V> struct alloc { typedef V *pointer; };
struct kc { int c = 1; };
template <typename V, typename Al = alloc<V>> class tree {
  typedef typename at<Al>::pointer VP; typedef nt<V, VP> NT;
protected: typedef typename NT::_Header_t _Header_t;
  template <typename K, bool = __is_pod(K)> struct impl : public kc, public _Header_t { impl() : _Header_t() {} };
  impl<kc> _M_impl;
public: int h() { return _M_impl._M_header + _M_impl.c; } };

struct ro { int k; bool operator<(const ro &o) const { return k < o.k; } int get() const { return k; } };
int main() { std::set<ro> s; s.insert(ro{3}); s.insert(ro{1}); s.insert(ro{3}); std::vector<ro> v (s.begin (), s.end ()); printf("%d %d %d\n", (int)s.size(), v[0].get(), v[1].get()); }
