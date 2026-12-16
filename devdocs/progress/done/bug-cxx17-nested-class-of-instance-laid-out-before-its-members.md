---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: a nested class of a class template instance was laid out with no field when a later member needed its size
---

CxtCloneMembers deferred every nested class's bases and members to the end of the enclosing instance, for nlohmann's forward-declared struct data defined after a sibling. A later member needing the layout (`SmallVector<SMSNode, 8> Dense;` after `struct SMSNode { ... };`) laid SMSNode out empty: llvm SparseMultiSet "no member named 'Prev'" in C, a silent size error where nothing named the fields. A nested class defined where it is declared (no member past the next sibling: CxtNestedDefinedLater) is now cloned in place (CxtCloneNested); only a later definition waits.

Test: cpp17/nested_class_of_a_template_is_complete_for_a_later_member_that_needs_its_size.
