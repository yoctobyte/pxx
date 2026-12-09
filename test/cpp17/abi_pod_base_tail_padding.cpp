// equal to g++: a POD base's tail padding is never reused by a derived
// class (Itanium "POD for the purpose of layout", C++98 POD), bit-fields
// included; a non-POD base's is (constructor, private data, virtual)
#include <stdio.h>
struct P1 { int a; char b; };
struct Q1 : P1 { char c; };
class P2 { int a; char b; public: int get() { return a; } };
struct Q2 : P2 { char c; };
struct P3 { int a; char b; P3() { } };
struct Q3 : P3 { char c; };
struct P4 { int a; char b; P1 m[2]; };
struct Q4 : P4 { char c; };
struct P5 { int a; char b; virtual void f() { } };
struct Q5 : P5 { char c; };
struct P6 { int &r; char b; };
struct P7 { long a; short s; };
struct Q7 : P7 { short t; int u; };
struct B { unsigned x : 3; };
struct D : B { unsigned y : 4, z : 4; };
struct B2 { unsigned x : 3; B2() { } };
struct D2 : B2 { unsigned y : 4; };
int main() { D d; d.x = 5; d.y = 9; d.z = 3;
  printf("%d %d %d | %d %d %d\n", (int)sizeof(D), (int)sizeof(D2), (int)alignof(D), d.x, d.y, d.z);
  printf("%d %d %d %d %d %d\n", (int)sizeof(Q1), (int)sizeof(Q2), (int)sizeof(Q3), (int)sizeof(Q4), (int)sizeof(Q5), (int)sizeof(Q7)); return 0; }
