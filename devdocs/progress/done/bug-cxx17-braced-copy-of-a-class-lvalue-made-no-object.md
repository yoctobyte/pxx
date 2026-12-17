---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: T{obj} of a class without user constructors, from a glvalue of the class, was a cast of the lvalue that made no object; as a member call's object it emitted `(t = , &t)` (cmake cmCoreTryCompile, regression from 3fbed23fe0)
---

# A braced copy of a class lvalue made no object

3fbed23fe0 made `T{obj}`, with obj of class T or derived from it, copy
from obj instead of initializing T's first member. It did so by
CxsConvert (obj, T) and a cnkCast over it. CxsConvert leaves an lvalue of
the same class as it is, so nothing made the copy. As a declaration's
initializer the copy happened anyway; as the object of a member call it
did not. The temporary was assigned an empty expression, `(t1 = , &t1)`,
which the C stage rejects ("expected C expression"). cmake
cmCoreTryCompile.cxx: `cmArgumentParser<Arguments>{ TryCompileBaseArgParser
}.Bind (...)`. pxx2 bisected it.

Fix: compiler/cxx_sema.inc CxsInitListTo. A prvalue of T itself is still
the object (a cast). From a glvalue, or from a derived object, the node is a
construction (CxsConstructNode), the copy or the move.

Test: test/cpp17/braced_copy_of_a_class_object_constructs_a_copy.
The published compiler fails on it.
