// C++ frontend: static data members and static member functions, namespaces
// (nested, using-directive, using-declaration, ::global), equal to g++.
// feature-cpp-a-cfront-style-cpp-frontend-lowered-to-c
#include <stdio.h>

static int level = 1;

class Registry {
public:
    static int count;
    static const int limit = 3;
    int id;
    Registry() { id = ++count; }
    static int made() { return count; }
    static bool full() { return count >= limit; }
    int ident() const { return id * 100 + count; }
};

int Registry::count = 0;

namespace geo {
    int level = 2;
    struct Pt { int x, y; };
    int dot(Pt a, Pt b) { return a.x * b.x + a.y * b.y; }
    namespace inner {
        int level = 3;
        int scaled(int v) { return v * level; }
    }
    int outer() { return inner::scaled(level) + ::level; }
}

namespace counters {
    int ticks = 0;
    void tick() { ticks++; }
}

int main()
{
    printf("made %d\n", Registry::made());
    Registry a, b;
    printf("made %d full %d\n", Registry::made(), (int)Registry::full());
    Registry c;
    printf("full %d limit %d ident %d %d\n", (int)c.full(), Registry::limit, a.ident(), c.ident());
    Registry::count = 10;
    printf("count %d via object %d\n", Registry::count, b.count);

    geo::Pt p = {2, 3}, q = {4, 5};
    printf("dot %d\n", geo::dot(p, q));
    printf("levels %d %d %d %d\n", level, geo::level, geo::inner::level, geo::outer());
    {
        using namespace counters;
        tick();
        tick();
    }
    using counters::tick;
    tick();
    printf("ticks %d\n", counters::ticks);
    return 0;
}
