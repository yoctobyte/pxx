// C++ frontend: operator overloading -- member and free binary operators,
// compound assignment, comparison, unary minus, prefix and postfix ++,
// operator[] returning a reference, operator(), operator= ; equal to g++.
// feature-cpp-a-cfront-style-cpp-frontend-lowered-to-c
#include <stdio.h>

class Vec {
public:
    int x, y;
    Vec(int a = 0, int b = 0) : x(a), y(b) {}
    Vec operator+(const Vec &o) const { return Vec(x + o.x, y + o.y); }
    Vec operator-() const { return Vec(-x, -y); }
    Vec &operator+=(const Vec &o) { x += o.x; y += o.y; return *this; }
    bool operator==(const Vec &o) const { return x == o.x && y == o.y; }
    int &operator[](int i) { return i == 0 ? x : y; }
    Vec &operator++() { ++x; return *this; }
    Vec operator++(int) { Vec old = *this; ++y; return old; }
};

static Vec operator*(int k, const Vec &v) { return Vec(k * v.x, k * v.y); }

class Adder {
public:
    int base;
    Adder(int b) : base(b) {}
    int operator()(int v) const { return base + v; }
};

class Cell {
public:
    int v, writes;
    Cell() : v(0), writes(0) {}
    Cell &operator=(int n) { v = n; writes++; return *this; }
};

static void show(const char *tag, const Vec &v) { printf("%s (%d,%d)\n", tag, v.x, v.y); }

int main()
{
    Vec a(1, 2), b(10, 20);
    Vec c = a + b;
    show("a+b", c);
    show("-a", -a);
    show("3*b", 3 * b);
    show("a+b+a", a + b + a);
    c += a;
    show("c+=a", c);
    printf("eq %d %d\n", (int)(a == Vec(1, 2)), (int)(a == b));
    c[0] = 99;
    c[1] += 1;
    show("idx", c);
    ++a;
    show("++a", a);
    Vec old = a++;
    show("old", old);
    show("a++", a);
    Adder add5(5);
    printf("call %d\n", add5(37));
    Cell cell;
    cell = 7;
    cell = 8;
    printf("cell %d writes %d\n", cell.v, cell.writes);
    return 0;
}
