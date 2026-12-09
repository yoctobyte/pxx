---
title: "C++17: a bit-field after a POD base reuses the base's tail padding (sizeof differs from g++)"
status: done
owner: unassigned
area: cxx17-abi
---

# C++17: sizeof(D) is 4, g++ says 8

```c++
struct B { unsigned x : 3; };
struct D : B { unsigned y : 4, z : 4; };
```

g++ (Itanium): B is a POD for layout, so its tail padding is not reused.
y starts at byte 4 and sizeof(D) is 8. pxx gives 4. The values read back
correctly; only the layout differs from g++, which is an ABI mismatch
when D crosses an object boundary.

cxx_abi.inc already keeps POD bases' tail padding for ordinary members
(CxaCPod, line ~1527), so this is probably how bit-field placement after
a base reads the data size. Found while fixing
bug-c-cxx17-bitfields-sharing-a-byte-dropped (done).

## Done, 2026-12-10

Not bit-field specific. cxx_abi already never reuses a POD base's tail
padding (CxaCPod), but nothing ever set cdfPodLayout, so every base counted
as non-POD and `struct H : G { char c; }` over `struct G { int a; char b; }`
was 8 bytes where g++ says 12. cxx_abi_bridge now computes POD for the
purpose of layout itself (CxbPodForLayout, the C++98 definition): no base,
no virtual, no user-declared constructor, destructor or copy assignment, no
private or protected data, no reference member, and all members POD.
Row: cpp17/abi_pod_base_tail_padding, equal to g++.
