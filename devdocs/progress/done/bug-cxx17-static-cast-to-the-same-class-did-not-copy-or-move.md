---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: static_cast<T>(x) / (T)x with x a glvalue of class T made no copy or move, and T(std::move(x)) of a class without user constructors called the implicit copy; llvm AnyTest.CopiesAndMoves
---

# static_cast to the same class did not copy or move

Two gaps:

- **static_cast<T> (e) to the same class, e a glvalue.** It was a no-op
  cast, so the result was e itself, not a new object. The standard
  makes it a direct-initialization ([expr.static.cast]/4): a copy from
  an lvalue, a move from an xvalue. llvm any_cast's
  `static_cast<T> (std::move (*any_cast<U> (&Value)))` moved nothing, so
  AnyTest.CopiesAndMoves counted one move too few. Now only a prvalue of
  the class stays the object itself.
- **The construction's move flag was dropped.** Sema's functional-cast
  and cast-to-class paths copy the construction node CxsConstructNode
  makes, then set CtNIVal to 0. That discarded its "implicit move
  constructor" flag, so `M (std::move (m))` (M an aggregate holding a
  unique_ptr) called the implicit copy. The binary then failed at load
  on an undefined unique_ptr copy constructor. Both paths now keep the
  flag.

Fix: compiler/cxx_sema.inc.

AnyTest is now 4/4 (ADTTests AnyTest + UniqueFunction + FunctionRef: 19/20).

Test: test/cpp17/static_cast_to_the_same_class_from_a_glvalue_copies_or_moves.
The published compiler double-frees on it.
