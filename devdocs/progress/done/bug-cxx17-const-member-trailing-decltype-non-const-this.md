# bug: a const member function's trailing decltype saw a non-const `this`

libstdc++ std::map (llvm VirtualFileSystem.cpp's
`std::map<std::string, std::unique_ptr<InMemoryNode>, std::less<>>`):

    template<typename _Kt>
      auto find(const _Kt& __x) const -> decltype(_M_t._M_find_tr(__x))
      { return _M_t._M_find_tr(__x); }

The return type picked the non-const _M_find_tr (an iterator), the body
the const one (a const_iterator), and the return had no conversion: "no
viable function for a call to `_Rb_tree_iterator`" at stl_map.h:1291.

Two causes:
- CxsDecltypeIn resolved a decltype written in a parameter list with the
  caller's `this` (none, or the caller's cv). It now takes the owning member
  function's class and cv. For a template's instance the scope is the clone
  of its parameters, which it owns; its CtDInner is the pattern's.
- In an unevaluated operand a field name took its declared type, without the
  cv of `this`. It now carries `this`'s cv, except mutable, static and
  reference members. decltype(m) itself is still the declared type
  (CxsDecltypeOf takes CtDType for an id-expression).

Test: cpp17/const_member_trailing_decltype_sees_const_this.
