---
title: "C++17: pointer arithmetic over a class used only through pointers stepped one byte"
status: done
owner: claude-dupwt
area: cxx17-frontend
created: 2026-12-11
summary: "FIXED 2026-12-11. The emitter defined a class in the lowered C only where something needed it by value; a class used only through pointers got a forward declaration, and the C stage stepped T* over the incomplete T by one byte. Pointer +/-, ++/--, +=/-=, subscripts and unary * now require the pointee defined (CxgNeedPointee). Found by pxx2: pxx-built cc1 -O2 on libiberty cp-demangle.c crashed in ipa_vr::known_p, because ipa-icf-gimple.cc instantiated vec<ipa_jump_func, va_gc>::operator[] with ipa_jump_func incomplete (jf = data + i bytes). Test test/cpp17/pointer_arithmetic_over_pointer_only_class.cpp (g++ and new: 192 128 64 128 64 128 5 4; old: 3 2 1 0 0 2 5 4)."
---

# Pointer arithmetic over a pointer-only class stepped one byte

```cpp
struct elem { long a[8]; };
template <typename T> struct vec { unsigned n;
  T *address () { return (T *) (this + 1); }
  T &operator[] (unsigned i) { return address ()[i]; } };
// &(*v)[3] - &(*v)[0]: g++ 192 bytes, pxx 3
```

The lowered C held only `struct cx2elem;`. pxx's C stage accepts
arithmetic on a pointer to an incomplete struct and uses a stride of 1;
gcc rejects it. A hard error in the C stage would have caught this at once
(left to the C backend owner).
