// C++ frontend: the everyday C++11 bits -- `using` aliases, scoped enums,
// nested types (used inside, outside and in out-of-class members), friend
// declarations and inline friend functions, `auto` locals, range-based for
// over arrays (by value, by reference, by const reference), default member
// initialisers (with and without a user constructor, overridden by the
// initialiser list). Equal to g++.
// feature-cpp-a-cfront-style-cpp-frontend-lowered-to-c
#include <stdio.h>

enum class Color { Red, Green = 5, Blue };
enum class Size : unsigned char { Small = 1, Large = 9 };

using Count = unsigned int;

template <class T>
struct Box {
    T value;
    Box(T v) : value(v) {}
};
using IntBox = Box<int>;

struct Point {
    int x = 1;
    int y = 2;
    friend int dot(const Point &a, const Point &b);
    friend Point flip(const Point &p) { Point r; r.x = p.y; r.y = p.x; return r; }
};

int dot(const Point &a, const Point &b) { return a.x * b.x + a.y * b.y; }

class Counter {
public:
    int hits = 10;
    int step = 1;
    const char *label = "ctr";
    Counter() {}
    Counter(int s) : step(s) {}
    void tick() { hits += step; }
};

class Inventory {
public:
    struct Item {
        int id;
        int qty;
        int worth() const { return id * qty; }
    };
    enum Kind { Tool, Food };
    typedef int Id;
    enum { Capacity = 4 };
    Item items[Capacity];
    Kind kinds[Capacity];
    int n = 0;
    void add(Id id, int q, Kind k);
    Item best() const;
};

void Inventory::add(Id id, int q, Kind k)
{
    items[n].id = id;
    items[n].qty = q;
    kinds[n] = k;
    n++;
}

Inventory::Item Inventory::best() const
{
    Item b = items[0];
    for (int i = 1; i < n; i++)
        if (items[i].worth() > b.worth()) b = items[i];
    return b;
}

static const char *name(Color c)
{
    switch (c) {
    case Color::Red: return "red";
    case Color::Green: return "green";
    default: return "blue";
    }
}

int main()
{
    Point p;
    Point q;
    q.x = 3;
    Point f = flip(q);
    printf("dot %d flip %d %d\n", dot(p, q), f.x, f.y);

    auto d = dot(p, q) * 2;
    auto half = d / 4.0;
    auto pp = &p;
    auto *pq = &q;
    const auto &rq = q;
    auto bx = IntBox(41);
    printf("auto %d %.2f %d %d %d %d\n", d, half, pp->y, pq->x, rq.x, bx.value + 1);

    int arr[] = {5, 6, 7};
    int s = 0;
    for (int v : arr) s += v;
    for (auto &v : arr) v *= 2;
    for (const auto &v : arr) s += v;
    printf("range %d %d\n", s, arr[2]);

    Count c = 7;
    printf("count %u\n", c);
    Color col = Color::Green;
    printf("color %s %d %d %d\n", name(col), (int)Color::Blue, (int)Size::Large,
           col == Color::Green ? 1 : 0);

    Counter c1;
    Counter c2(5);
    c1.tick();
    c2.tick();
    printf("counter %d %d %d %d %s\n", c1.hits, c1.step, c2.hits, c2.step, c2.label);

    Inventory inv;
    inv.add(1, 10, Inventory::Food);
    inv.add(7, 5, Inventory::Tool);
    Inventory::Item it = inv.best();
    Inventory::Id id = it.id;
    int food = 0;
    for (auto k : inv.kinds)
        if (k == Inventory::Food) food++;
    printf("inv %d %d cap %d food %d\n", id, it.worth(), (int)Inventory::Capacity, food);
    return 0;
}
