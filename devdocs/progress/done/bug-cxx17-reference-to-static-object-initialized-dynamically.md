---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: a namespace-scope or static-member reference bound to an object of static storage was bound at start-up, not constant-initialized; an earlier initializer copied it while still null (cmake's cmComputeLinkInformation DEFAULT from LinkEntry::DEFAULT: segfault in Compute, the Simple test and every link step); and `&ref` was taken as a C address constant
---

# Reference to a static object initialized dynamically

pxx2 found this from the all-pxx ctest subset (141/196). The red covered
the `Simple` test and every test that generates a link step.
cmComputeLinkDepends.cxx has
`std::string const& cmComputeLinkDepends::LinkEntry::DEFAULT = cmLinkItem::DEFAULT;`.
g++ puts it in .data with a relocation ([basic.start.static]/2: constant
initialization); pxx bound it in the init function.
cmComputeLinkInformation.cxx's
`namespace { const std::string& DEFAULT = cmComputeLinkDepends::LinkEntry::DEFAULT; }`
could run first and copy a null pointer, so `linkEntry.Feature != DEFAULT`
segfaulted.

CxgGlobalDecl (cxx_emit.inc) now gives a reference whose initializer is a
C address constant a constant definition (CxgConstAddrLv). That covers a
static-storage variable, a `.` member of one, and an element of a static
array at a constant index. The reference is declared in place as a C
tentative definition and defined, with its initializer, after every global
(CxgLateDefs), so the object it names is already declared.

Also: CxgIsCConst took `&r` for a reference r as an address constant. The
C data then held `&(*r)`, read before r was bound. Such an address is now
dynamic, as g++ has it.

Test: cpp17/reference_to_a_static_object_is_bound_before_dynamic_initialization.
The frozen e7f32eaa4e compiler segfaults on it; it now matches g++ and is valgrind-clean.
