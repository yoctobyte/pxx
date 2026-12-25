---
slug: bug-cxx17-only-the-first-friend-template-of-a-name-is-a-candidate
track: C
prio: 40
type: bug
status: backlog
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
