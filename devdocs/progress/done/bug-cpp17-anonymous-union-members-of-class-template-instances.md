---
slug: bug-cpp17-anonymous-union-members-of-class-template-instances
track: C
prio: 5
type: bug
blocked-by: []
created: 2026-12-09
owner: pxx
summary: an anonymous union in a class template instance kept the pattern's __anon_ field (basic_string _M_local_buf)
status: done
---

# Anonymous unions in class template instances

Workstream A models `union { ... };` in a class as a field `__anon_<u>` of the
anonymous class u (CpAnonMemberField). `CxtCloneMembers` now names the
instance's field after the cloned union and types it as the clone.

Row: cpp17/template_defaults_sfinae (S<char>::buf).
