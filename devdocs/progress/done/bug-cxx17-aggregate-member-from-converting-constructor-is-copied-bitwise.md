---
title: "C++17: an aggregate member initialized through a converting constructor is built in a temporary and copied bitwise"
status: done
owner: claude-pxx
area: cxx17-frontend
created: 2026-12-12
summary: "FIXED 2026-12-12 (CxgListInPlace: such a list is built in place like one with bases). struct P { std::string k; }; P p{\"ab\"}; aborts in free(): the member is constructed in a temporary, then the bytes are copied into the aggregate (no copy constructor, no elision), so a self-pointer (std::string's SSO _M_p) points at the dead temporary. g++ constructs the member in place."
---

# Aggregate member from a converting constructor

```cpp
extern "C" int printf(const char*, ...);
struct S {
  const char* p; char buf[8];
  S(const char* s) { p = buf; buf[0] = s[0]; buf[1] = 0; printf("ctor %d\n", (int)(p == buf)); }
  S(const S& o) { p = buf; buf[0] = o.buf[0]; buf[1] = 0; printf("copy\n"); }
  ~S() { printf("dtor %d\n", (int)(p == buf)); }
};
struct P { S k; };
struct Q { int a; S k; };
int main() {
  P p{"ab"};     printf("p %d\n", (int)(p.k.p == p.k.buf));
  Q q{1, "cd"};  printf("q %d\n", (int)(q.k.p == q.k.buf));
  P r = {"ef"};  printf("r %d\n", (int)(r.k.p == r.k.buf));
}
```

g++ prints `1` everywhere (constructed in place, no copy). pxx (6446c78ba9)
prints `ctor 1` and then `p 0`, `q 0`, `r 0`, `dtor 0`: the constructor ran
on some other storage and the object was copied by bytes, without calling
the copy constructor.

With `std::string` the stale `_M_p` points into the dead temporary's SSO
buffer, and the destructor's `free()` aborts:
`struct P { std::string key_; }; P p{"ab"};`

Found while reducing jsoncpp (cmake's Utilities/cmjsoncpp) for the
json_value runaway; jsoncpp's `PathArgument`/`Path` code does this shape.

Fix direction: when the element's initializer selects a constructor, run it
at the member's address (as CxgListInto does for bases) instead of
materializing a temporary.

## Fixed 2026-12-12

CxgListInPlace (cxx_emit.inc) widens CxgListBases: a class list is built in
place (CxgListInto) when it has bases or when one of its elements is a
constructor call, a call returning the class through a hidden pointer, or a
nested list that is itself built in place. CxgListInto constructs such a
member at its address (CxgConstructInto / CxgCallInto). A global's dynamic
initialization tries CxgInitInto before the assignment. Unions keep the
old path.

Test: cpp17/aggregate_member_built_by_its_constructor_in_place.
Found alongside: destructors of static-storage objects never run
(bug-cxx17-destructors-of-static-storage-objects-never-run).
