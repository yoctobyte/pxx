---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: &C::ID of a static const integral member defined in this unit was the address of a temporary holding its value; llvm RTTIExtends' isa<> never matched (VirtualFileSystemTest.Visit)
---

# The address of a defined static const member was a temporary

CxgAddr folds a static const integral member with an initializer and
binds a temporary holding its value, for a member that may have no
definition to link to. It did so also when this unit defines the member
(`const char ProxyFileSystem::ID = 0;`), whose object it emits.
llvm's RTTIExtends `static const void *classID () { return &ThisT::ID; }`
then returned a temporary's address in VirtualFileSystem.cpp and the
symbol's in the test units, which only declare ID. isa<ProxyFileSystem>
was false (VirtualFileSystemTest.Visit).

Fix: compiler/cxx_emit.inc. CxgFoldedConstMember does not fold a member
marked cdfDefined.

Test: test/cpp17/address_of_a_defined_static_const_member_is_the_object.
The published compiler prints 0 0 0 0 0.
