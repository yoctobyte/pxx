---
summary: "Pascal: a field named like an inherited property or method (or any other mix of kinds) did not hide it"
type: bug
prio: 50
track: P
status: done
---
# A member of another kind does not hide the inherited one

Each lookup (field, property, method, class variable, class constant) walked the ancestors for its own kind alone, so `b.Value` read the inherited property where TBar declares a field `Value`. NearerMember asks the classes in between for the other kinds; UClsLevelHidesMeth does so for the overload walks. Silent, also in v458. Tests: `test_a_member_of_another_kind_hides_the_inherited_one`, `test_members_locals_and_overloads_by_scope`, `test_a_field_named_like_an_inherited_default_property`.
