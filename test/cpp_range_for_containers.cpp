// C++ frontend: range-based for over a container whose begin()/end() return
// pointers -- by value, by reference, through a reference to the container,
// begin()/end() inherited from a template base, break and continue. Equal to g++.
// feature-cpp-a-cfront-style-cpp-frontend-lowered-to-c
#include <stdio.h>

template <class T, int N>
class Vec {
    T data[N];
    int used;
public:
    Vec() : used(0) {}
    void push(T v) { data[used++] = v; }
    T *begin() { return data; }
    T *end() { return data + used; }
};

struct P { int a; int b; };

class Bag : public Vec<P, 3> {};

int main()
{
    Vec<int, 8> v;
    for (int i = 1; i <= 5; i++) v.push(i * i);
    int s = 0;
    for (int x : v) s += x;
    for (auto &x : v) x += 1;
    Vec<int, 8> &r = v;
    for (const auto &x : r) printf("%d ", x);
    printf("sum %d\n", s);
    Bag b;
    P p1 = {1, 2}, p2 = {3, 4};
    b.push(p1);
    b.push(p2);
    for (auto &p : b) p.a *= 10;
    for (P p : b) printf("(%d,%d) ", p.a, p.b);
    printf("\n");
    for (int x : v) { if (x == 5) continue; if (x > 17) break; printf("%d;", x); }
    printf("\n");
    return 0;
}
