---
title: "C++17: static_cast<T&&> of a scalar lvalue took the address of a temporary"
status: done
owner: claude-dupwt
area: cxx17-frontend
---

# C++17: static_cast<T&&>(t) of a scalar is the same object

Reported by pxx: a forwarding call `f(fw<A>(a)...)` crashed. With T = int,
`template<class T> T&& fw(T& t) { return static_cast<T&&>(t); }` was
emitted as `return &(((int)((*t))));`, the address of a cast temporary.
`std::move` and `std::forward` of any scalar went through the same path.

Sema types a cast to a reference as its referent, with a glvalue
category. The emitter's reference-cast branch tested the declared type,
which is no longer a reference by then, so the value-cast path ran. The
emitter now sends any explicit cast with a glvalue category to the
object path, `(*(T *)&operand)`. Class types already took that path.

Test: `test/cpp17/forward_scalar.cpp` in the `--cxx17` row (scalars,
classes, `T&` forwarding, std::move/forward, a pack forwarded through
`fw<A>(a)...`).
