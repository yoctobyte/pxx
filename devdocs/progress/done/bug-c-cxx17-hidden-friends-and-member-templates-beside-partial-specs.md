---
title: "C++17: friends defined in class templates; member templates of a class template with a partial specialization"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: hidden friends, and member templates beside partial specs

Found working through the census's `set`, `map` and `list_deque`. All
three stopped at the range-for's `operator!=`, and then at
`std::allocator`'s converting constructor.

- **Friends defined in a class template**
  (`friend bool operator!=(const It &, const It &) { ... }` in
  `_Rb_tree_iterator` and `_List_iterator`): the parser declares the
  friend once in the enclosing namespace, typed with the pattern's
  types. It was a candidate for every instance and was analysed itself,
  so the error was "member access on a non-class (ns::It<...> const)".
  Changes:
  - Each class instance now gets its own instance of the friend
    (`CxtInstFriends`), typed under the instance's arguments.
  - Its body is instantiated on use, in the instance's class scope
    (`CxtFriendClassOf`).
  - The pattern's friend is no longer a candidate (`CxsOverloadSet`)
    and is not analysed (`CxsIsTemplated`), via `CxtIsPatternFriend`.
- **Member function templates of a class template with any partial
  specialization**, even a declaration-only one: every call failed
  ("could not deduce T"). `CxtDedFinish` pushes the enclosing
  instance's context, and choosing that instance's specialization
  (`CxtMatchSpec`) re-initialised the global deduction state. That wiped
  out the member template's deduced slots. `CxtMatchSpec` now saves and
  restores them, and `CxtWhy`. This was std::allocator's
  `template<class U> allocator(const allocator<U>&)`, which sits beside
  the `allocator<const T>` partial specializations.

Test: `test/cpp17/hidden_friends_and_member_templates.cpp` in the
`--cxx17` row. Where the census now stops:
- `set`: `_Rb_tree_impl`'s constructor.
- `map`: `tuple`.
- `list_deque`: the deque iterator's `operator-`, a friend template.
- `vector`: `emplace_back` "has no definition".
