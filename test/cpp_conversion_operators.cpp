// C++ frontend: user-defined conversion operators -- in conditions, `!`,
// arithmetic and comparisons, casts (C and static_cast), initialisers,
// assignments, arguments, through a reference and a base class, defined
// out of class, and choosing by target type. Equal to g++.
// feature-cpp-a-cfront-style-cpp-frontend-lowered-to-c
#include <stdio.h>

class Handle {
    int fd;
public:
    Handle(int f) : fd(f) {}
    operator bool() const { return fd >= 0; }
};

class Meters {
    double v;
public:
    Meters(double x) : v(x) {}
    operator double() const;
};

Meters::operator double() const { return v; }

class Code {
public:
    int n;
    const char *s;
    Code(int a, const char *b) : n(a), s(b) {}
    operator int() const { return n; }
    operator const char *() const { return s; }
};

class Labelled : public Code {
public:
    Labelled() : Code(7, "seven") {}
};

static double twice(double d) { return d * 2; }
static int idOf(int x) { return x; }
static void say(const char *t) { printf("say %s\n", t); }

int main()
{
    Handle ok(3), bad(-1);
    if (ok) printf("ok open\n");
    if (!bad) printf("bad closed\n");
    while (bad) { printf("never\n"); break; }
    printf("and %d\n", ok && !bad ? 1 : 0);

    Meters m(2.5);
    double d = m;
    double e = m + 1.0;
    printf("meters %.2f %.2f %.2f %d\n", d, e, twice(m), m > 2.0 ? 1 : 0);
    printf("casts %d %d\n", (int)(double)m, static_cast<int>(static_cast<double>(m) * 4));

    Code c(42, "answer");
    int i = c;
    const char *t = c;
    i = i + c;
    say(c);
    printf("code %d %s %d\n", i, t, idOf(c));

    Labelled l;
    const Code &r = l;
    int j = r;
    printf("based %d %s\n", j, (const char *)l);
    return 0;
}
