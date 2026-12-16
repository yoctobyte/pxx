---
owner: claude-dupwt
status: done
created: 2026-12-12
area: cxx17-frontend
summary: sizeof of a GNU variable-length array is 1
---

`int n = 3; char w[n]; sizeof w` prints 1 with pxx, 3 with g++ (GNU extension in C++). Found beside the constexpr bound work, probe ce5.cpp.

Fixed by eaddb7ef75 (pxx2): a GNU variable-length array keeps its runtime bound.
