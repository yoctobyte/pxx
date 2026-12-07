// C++ frontend: multiple inheritance (non-virtual) -- fields and methods of
// every base, from outside and inside the derived class; constructor
// arguments for each base, construction and destruction order; upcasts to
// each base by pointer (null stays null) and reference, as arguments and in
// initialisers; virtual functions of the first base overridden, those of a
// further base called through it; a three-base chain. Equal to g++.
// feature-cpp-a-cfront-style-cpp-frontend-lowered-to-c
#include <stdio.h>

class Named {
public:
    const char *name;
    Named(const char *n) : name(n) { printf("  Named(%s)\n", n); }
    ~Named() { printf("  ~Named(%s)\n", name); }
    const char *getName() const { return name; }
};

class Shape {
public:
    int sides;
    Shape(int s) : sides(s) { printf("  Shape(%d)\n", s); }
    virtual ~Shape() { printf("  ~Shape\n"); }
    virtual double area() const { return 0; }
    int corners() const { return sides; }
};

class Coloured {
public:
    int colour;
    Coloured() : colour(0) { printf("  Coloured()\n"); }
    void paint(int c) { colour = c; }
    virtual const char *kind() const { return "coloured"; }
};

class Square : public Shape, public Named, public Coloured {
public:
    double side;
    Square(double s, const char *n) : Shape(4), Named(n), side(s) { printf("  Square\n"); }
    ~Square() { printf("  ~Square\n"); }
    double area() const { return side * side; }
    void describe() const { printf("%s: %d sides, area %.1f, colour %d\n", name, sides, area(), colour); }
    void recolour() { paint(colour + 1); }
};

static void showName(const Named &n) { printf("named %s\n", n.getName()); }
static int colourOf(const Coloured *c) { return c ? c->colour : -1; }
static double areaOf(const Shape *s) { return s->area(); }

int main()
{
    printf("make\n");
    Square sq(3, "sq");
    sq.paint(5);
    sq.recolour();
    sq.describe();
    printf("outside %s %d %d %d\n", sq.getName(), sq.corners(), sq.colour, sq.sides);

    showName(sq);
    Square *p = &sq;
    Square *none = 0;
    printf("colour %d %d\n", colourOf(p), colourOf(none));
    printf("area %.1f\n", areaOf(p));
    Coloured *c = p;
    Named &nr = sq;
    printf("via bases %d %s %s\n", c->colour, nr.name, c->kind());
    printf("same %d\n", (void *)c != (void *)p ? 1 : 0);

    printf("heap\n");
    Shape *s = new Square(2, "heap");
    printf("heap area %.1f\n", s->area());
    delete s;
    printf("end\n");
    return 0;
}
