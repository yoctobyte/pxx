---
title: "C++17: a friend function template defined in a class template"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: the deque iterator's mixed-constness operator-

Reduced by pxx2 from the list_deque e2e case:
`template<class R2, class P2> friend difference_type operator-(const
_Self&, const _Deque_iterator<T, R2, P2>&)` sits next to the plain
hidden friend `operator-(const _Self&, const _Self&)`. pxx said `no
viable function for operator-`.

Three gaps:
- `CxtInstFriends` instantiated only non-template friends. Each class
  instance now gets its own friend template, whose function is typed
  under the instance's arguments while its own parameters are left to
  deduction. Its body is analysed in the class's context.
- The friend's parameter scope hangs off the template's `template<...>`
  scope, not the class's. `CxtFriendHost` skips past it, both for
  instantiation and for hiding the pattern from overload sets.
- `CpSameRedeclType` treated an injected class name (`_Self`) as equal
  to any `It<...>`, so the template was merged into the plain friend as
  a redeclaration. The injected name now equals only `It<its own
  parameters>` (`CpIsOwnArgs`, which inside the class body reads the
  parameters from the parameter scope).

Test: `test/cpp17/friend_template_in_class_template.cpp` in the
`--cxx17` row. The e2e list_deque case moves on to stl_list.h.
