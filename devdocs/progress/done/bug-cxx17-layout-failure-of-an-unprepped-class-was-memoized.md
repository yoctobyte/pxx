---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: a class laid out before its members' template-ids were resolved failed, and the failure was memoized for good; a std::map node of it had `_M_storage[]` (0 bytes) until 22c53e0fbe made that an error (cmake cmCPackIFWPackage)
---

# A layout failure of an unprepped class was memoized

CxbClass0 memoizes a failed layout (-2). A failure only because instances
are still being cloned is exempt. cmCPackIFWPackage was first laid out as
the second of std::pair<const std::string, cmCPackIFWPackage>, a std::map
node's value. That happened before CxsPrepClass had resolved its member
`std::map<std::string, std::string> DisplayName`, still a template-id
(ctkSpecial), and no instance of it was being cloned. The failure stuck.
At emission the node's `unsigned char _M_storage[sizeof(_Tp)]` could not
fold. Until 22c53e0fbe that became `[]`, a node too small for its value in
pxx-built cmake. Since then it is the hard error pxx2 reported, "the array
bound of member _M_storage is not a constant expression".

Fix: compiler/cxx_abi_bridge.inc. A member whose type is still a
template-id makes the failure one of not yet (CxbSawCloning), so it is not
memoized. The bound error also names the class.

Test: test/cpp17/map_of_a_class_with_map_members_has_full_size_nodes. It
covers only the shape: the early layout came from cmake's include order,
and my reductions did not reproduce it. The published compiler passes it.
Verified on the real unit: cmCPackIFWPackage.cxx compiles.
