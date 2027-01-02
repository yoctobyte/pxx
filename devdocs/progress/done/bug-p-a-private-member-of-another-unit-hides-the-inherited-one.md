---
summary: "Pascal: a member private to another unit was taken where fpc takes the visible ancestor's member"
type: bug
prio: 50
track: P
status: done
---
# A private member of another unit hides the inherited one

ClassHelperRecFor, which every written member name passes, goes on up past a member that cannot be seen from here; the receiver is then looked at as the ancestor (SeenAsAncestor). Silent: `F := F + 1` wrote into a private string. Also in v458. Tests: `test_members_private_to_another_unit`, `test_writing_past_a_member_private_to_another_unit`.
