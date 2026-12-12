---
title: "C++17: sizeof of an instance met while parsing laid out unresolved member types (std::map<std::string, V>::const_iterator, a zero-size node)"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-12. The constexpr evaluator lays a class out on demand for sizeof, after CxePrepHook (CxsPrepClass) resolves its member types. That hook was installed only in CxsAnalyze, after parsing, while the layout hook was installed before. A sizeof met while parsing, here `unsigned char _M_storage[sizeof (_Tp)]` of __aligned_membuf<pair<const string, V>>, reached through `std::map<std::string, V>::const_iterator` named in a function body, laid pair out with its `const string first` still a template-id. The layout failed, the bound became `[]`, and the tree node had size 0: the program divided by zero or crashed. compiler.pas now installs CxePrepHook with the layout hook. Found by ninja (state.cc, build_log.cc, clean.cc). Test test/cpp17/sizeof_instance_through_member_typedef_while_parsing.cpp."
---

Found replaying ninja 1.12.1 through pxx. Reduced to:

```cpp
template <typename C> struct Str { C *p; long n; C buf[16]; };
template <typename A, typename B> struct Pair { A a; B b; };
template <typename T> struct Buf { unsigned char st[sizeof (T)]; };
template <typename T> struct Node { int color; Buf<T> b; };
template <typename T> struct It { Node<T> *n; };
template <typename K> struct M { typedef It<Pair<K, int> > ci; };
int f () { M<Str<char> >::ci i; return sizeof (*i.n); }   // g++ 44, pxx 4
```

Naming `It<Pair<Str<char>, int> >` directly was right; only the route
through the member typedef, substituted while parsing, left Str<char> a
template-id.

Still open: a failed array bound in a class template instance quietly
becomes a flexible array member. It should be an error.
