// C++ frontend: copy constructors and value semantics -- copy-initialisation,
// pass by value (a caller-owned copy, destroyed at the end of the full
// expression), return by value (NRVO for a named local, elision for a
// temporary, a copy otherwise), temporaries destroyed in reverse order, an
// implicit copy constructor for a class with a copyable member, slicing copy
// of a derived object. Output equal to g++.
// feature-cpp-a-cfront-style-cpp-frontend-lowered-to-c
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int live = 0;

class Str {
public:
    char *p;
    Str(const char *s) { p = (char *)malloc(strlen(s) + 1); strcpy(p, s); live++; printf("  make %s\n", p); }
    Str(const Str &o) { p = (char *)malloc(strlen(o.p) + 1); strcpy(p, o.p); live++; printf("  copy %s\n", p); }
    ~Str() { printf("  drop %s\n", p); free(p); live--; }
    int len() const { return (int)strlen(p); }
    Str operator+(const Str &o) const {
        char buf[64];
        strcpy(buf, p);
        strcat(buf, o.p);
        return Str(buf);
    }
};

class Named {
public:
    int id;
    Str name;
    Named(int i, const char *n) : id(i), name(n) {}
};

class Base {
public:
    int b;
    Base(int v) : b(v) {}
    virtual int who() const { return 1; }
};

class Derived : public Base {
public:
    int d;
    Derived(int v) : Base(v), d(v * 2) {}
    int who() const { return 2; }
};

static int byValue(Str s) { printf("  in byValue %s\n", s.p); return s.len(); }
static int byRef(const Str &s) { return s.len(); }
static Str makeNamed(const char *s) { Str local(s); printf("  built\n"); return local; }
static Str makeTemp(const char *s) { return Str(s); }
static Str echo(Str s) { return s; }

int main()
{
    printf("copy-init\n");
    Str a("alpha");
    Str b = a;
    Str c(a);
    printf("pass by value\n");
    int n = byValue(a);
    printf("  n=%d\n", n);
    printf("pass by reference\n");
    printf("  n=%d\n", byRef(a));
    printf("return a named local\n");
    Str d = makeNamed("delta");
    printf("return a temporary\n");
    Str e = makeTemp("echo");
    printf("return a parameter\n");
    Str f = echo(e);
    printf("temporary in an expression\n");
    printf("  len %d\n", makeTemp("xyz").len());
    printf("operator+ chain\n");
    Str g = a + b + c;
    printf("  g=%s\n", g.p);
    printf("implicit copy of a member\n");
    Named n1(7, "seven");
    Named n2 = n1;
    printf("  n2 %d %s\n", n2.id, n2.name.p);
    printf("slicing\n");
    Derived dv(5);
    Base bs = dv;
    printf("  %d %d\n", bs.who(), bs.b);
    printf("live=%d\n", live);
    printf("end\n");
    return 0;
}
