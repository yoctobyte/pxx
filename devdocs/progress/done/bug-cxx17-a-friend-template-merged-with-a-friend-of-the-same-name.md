---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: in a class template, `friend bool operator==(const V&, const V&)` and `template<M> friend bool operator==(const V&, const V<B, M>&)` were merged as one redeclaration (in either order); json_view's == had no viable function
---

# A friend template merged with a friend of the same name

    template <class B, mode M> struct view {
      friend bool operator==(const view &, const view &);
      template <mode N> friend bool operator==(const view &, const view<B, N> &);
    };

Both friends are declared into the enclosing namespace.
compiler/cxx_parse_decl.inc's redeclaration loop compared their types
with CpSameRedeclType, which takes `view` and `view<B, N>` as the same
type, so the second friend was merged into the first. With the plain
friend first, neither call compiled. With the template first, `a == b`
ran the wrong body.

Fix: a friend function and a friend function template are never a
redeclaration of each other, so the loop skips a candidate whose
template-ness differs from the declaration's.

nlohmann json_view: six units (json_view_compare, _compare_values,
_edit, _edit_values, _image, _large) failed on `view == view`.

Test: test/cpp17/a_friend_and_a_friend_template_of_one_name_stay_two_functions.
