---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: an aggregate braced from one lvalue of its own (or a derived) class initialized its first member from it
---

[dcl.init.list]/3.2 copies the object from that element; pxx did so only for a prvalue element. llvm FeatureBitset's ': Bits{B}' (std::array from const std::array &) failed with no conversion from std::array const (SubtargetFeature.h, PPCTargetParser.cpp). CxsInitListTo now copy-initializes an aggregate from a single element of the class or a class derived from it, in any category.

Test: cpp17/aggregate_braced_from_one_object_of_its_class_is_copied_from_it.
