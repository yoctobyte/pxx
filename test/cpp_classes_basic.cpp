// C with classes, lowered to C by pxx's C++ frontend: classes, methods, this,
// constructors and destructors at scope exit, new/delete, single inheritance,
// virtual functions, references, overloading, default arguments.
// feature-cpp-a-cfront-style-cpp-frontend-lowered-to-c
#include <stdio.h>

class Counter {
public:
    int n;
    Counter(int start) : n(start) { printf("Counter(%d)\n", start); }
    ~Counter() { printf("~Counter(%d)\n", n); }
    void bump(int by = 1) { n += by; }
    int get() const { return n; }
};

class Shape {
public:
    const char *name;
    Shape(const char *nm) : name(nm) {}
    virtual ~Shape() { printf("~Shape %s\n", name); }
    virtual int area() const { return 0; }
    void describe() { printf("%s has area %d\n", name, area()); }
};

class Rect : public Shape {
public:
    int w, h;
    Rect(int ww, int hh) : Shape("rect"), w(ww), h(hh) {}
    ~Rect() { printf("~Rect %dx%d\n", w, h); }
    int area() const { return w * h; }
};

class Square : public Rect {
public:
    Square(int s) : Rect(s, s) { name = "square"; }
    int area() const { return Rect::area() + 0; }
};

static void twice(int &x) { x = x * 2; }
static int pick(int a) { return a + 1; }
static int pick(const char *s) { return s[0]; }
static int sum(int a, int b = 10, int c = 100) { return a + b + c; }

int scoped(int k)
{
    Counter c(k);
    if (k > 5) {
        Counter inner(k * 10);
        return inner.get() + 1;
    }
    for (int i = 0; i < 3; i++) {
        Counter loop(i);
        if (i == 1) continue;
        c.bump();
    }
    return c.get();
}

int main()
{
    Counter a(3);
    a.bump();
    a.bump(5);
    printf("a = %d\n", a.get());

    Shape *shapes[3];
    shapes[0] = new Rect(2, 3);
    shapes[1] = new Square(4);
    shapes[2] = new Shape("blob");
    for (int i = 0; i < 3; i++)
        shapes[i]->describe();
    for (int i = 0; i < 3; i++)
        delete shapes[i];

    Rect r(5, 6);
    Shape &sr = r;
    printf("via reference: %d\n", sr.area());

    int v = 21;
    twice(v);
    printf("twice: %d\n", v);
    printf("pick: %d %d\n", pick(41), pick("A"));
    printf("sum: %d %d %d\n", sum(1), sum(1, 2), sum(1, 2, 3));
    printf("scoped: %d\n", scoped(2));
    printf("scoped: %d\n", scoped(7));
    bool ok = v == 42 && true;
    printf("ok = %d\n", (int)ok);
    return 0;
}
