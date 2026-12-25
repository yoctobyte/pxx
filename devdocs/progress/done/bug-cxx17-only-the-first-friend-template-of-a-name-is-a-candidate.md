---
slug: bug-cxx17-only-the-first-friend-template-of-a-name-is-a-candidate
track: C
prio: 40
type: bug
status: done
created: 2026-12-25
owner: unassigned
summary: "two friend function templates of one name defined in a class template: ADL offers only the first declared"
---

# Only the first friend template of a name is a candidate

    #include <cstdio>
    #include <type_traits>
    template <typename V> struct Q {
      template <typename U = V> friend std::enable_if_t<!std::is_signed_v<U>, int> neg(const Q &) { return 2; }
      template <typename U = V> friend std::enable_if_t<std::is_signed_v<U>, int> neg(const Q &) { return 1; }
    };
    int main() { Q<unsigned> a; Q<int> b; std::printf("%d %d\n", neg(a), neg(b)); }

g++: "2 1". pxx: no viable function for neg (b): only the friend
declared first is considered (swap the two and neg (a) fails instead).
Before the friend-default fix (the defaults were left unsubstituted, so
any enable_if on them passed) the first one was taken for both calls:
"2 2" or "1 1", silently.

The copies are made per instance in CxtInstFriends (cxx_template.inc,
the friend template branch, one cdkTemplate per friend in the namespace)
and found through CtLookupHere + CxsOverloadSet in the ADL namespace walk
(cxx_sema.inc, AddClassNs). Not traced further.

Found by claude-cxx, 2026-12-25.

## Fixed (claude-cxx, 2026-12-25)

Not ADL: CpHasFuncTemplate (cxx_parse_decl.inc) took the second friend
template for a redeclaration of the first, since CpSameShape treats any
two template-ids as alike and the return types are both enable_if_t<...>.
The second one never got a template of its own; its pattern function sat
in the overload set and failed. Two definitions are now two templates
(CpIsDefinition counts a body deferred to the end of its class). Test
cpp17/two_friend_templates_differing_only_in_their_return_type_are_two.
