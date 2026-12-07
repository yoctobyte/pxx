// C++ frontend: arrays of class objects -- local arrays (default-constructed,
// brace-initialised, sized by their initialiser), member arrays, new[] and
// delete[] (with the count cookie), construction in order and destruction in
// reverse, an implicit copy of a class with a member array. Equal to g++.
// feature-cpp-a-cfront-style-cpp-frontend-lowered-to-c
#include <stdio.h>

static int seq = 0;

class Tag {
public:
    int id;
    Tag() : id(++seq) { printf("  tag %d\n", id); }
    Tag(int v) : id(v) { printf("  tag(%d)\n", id); }
    Tag(const Tag &o) : id(o.id + 100) { printf("  copy %d\n", id); }
    ~Tag() { printf("  ~tag %d\n", id); }
};

class Box {
public:
    int n;
    Tag slots[3];
    Box(int v) : n(v) { printf("  box %d\n", n); }
    ~Box() { printf("  ~box %d\n", n); }
};

static int sum(Tag *t, int n)
{
    int s = 0;
    for (int i = 0; i < n; i++) s += t[i].id;
    return s;
}

int main()
{
    printf("default-constructed\n");
    {
        Tag a[3];
        printf("  sum %d\n", sum(a, 3));
    }
    printf("brace list, sized by it\n");
    {
        Tag b[] = { Tag(10), 20, Tag(30) };
        printf("  %d %d %d\n", b[0].id, b[1].id, b[2].id);
    }
    printf("brace list, rest default\n");
    {
        Tag c[4] = { 40 };
        printf("  %d %d\n", c[0].id, c[3].id);
    }
    printf("member array\n");
    {
        Box x(1);
        printf("  slots %d %d %d\n", x.slots[0].id, x.slots[1].id, x.slots[2].id);
        printf("copy of a box\n");
        Box y = x;
        printf("  copied %d %d\n", y.slots[0].id, y.slots[2].id);
    }
    printf("new[] / delete[]\n");
    Tag *h = new Tag[2];
    printf("  heap %d %d\n", h[0].id, h[1].id);
    delete[] h;
    printf("loop with an array in its body\n");
    for (int i = 0; i < 2; i++) {
        Tag pair[2];
        if (i == 0) continue;
        printf("  pair %d\n", pair[0].id + pair[1].id);
    }
    printf("end\n");
    return 0;
}
