/* lib/crtl/include/cxxmacros.h: C++ idioms in plain C -- a class hierarchy
   with virtual functions and a virtual destructor, new/delete, scope-bound
   destruction (RAII) on every exit, a vector "template", generic max/min/
   swap, overloading on a type, nested exceptions with rethrow, namespaces.
   Equal to gcc (built with the header on -idirafter).
   feature-cpp-a-cfront-style-cpp-frontend-lowered-to-c */
#include <stdio.h>
#include <string.h>
#include <cxxmacros.h>

/* ---- a class hierarchy ---- */
CX_CLASS(Shape);
CX_VTABLE(Shape) {
    double (*area)(Shape *self);
    const char *(*name)(Shape *self);
    void (*destroy)(Shape *self);
};
CX_CLASS(Shape) { CX_VPTR(Shape); int id; };

static const char *Shape_name(Shape *self) { (void)self; return "shape"; }
static void Shape_fini(Shape *self) { printf("  ~Shape %d\n", self->id); }

CX_CLASS(Circle) { CX_BASE(Shape); double r; };
CX_VTABLE(Circle) { Shape_vtbl base; void (*grow)(Shape *self, double by); };

static double Circle_area(Shape *s) { CX_SELF(Circle, s); return 3.0 * self->r * self->r; }
static const char *Circle_name(Shape *s) { (void)s; return "circle"; }
static void Circle_fini(Circle *self) { printf("  ~Circle r=%.1f\n", self->r); Shape_fini(&self->base); }
static void Circle_destroy(Shape *s) { Circle_fini((Circle *)s); }
static void Circle_grow(Shape *s, double by) { CX_SELF(Circle, s); self->r += by; }

static const Circle_vtbl circle_vt = { { Circle_area, Circle_name, Circle_destroy }, Circle_grow };

static Circle *Circle_init(Circle *self, int id, double r)
{
    self->base.vptr = &circle_vt.base;
    self->base.id = id;
    self->r = r;
    printf("  Circle %d\n", id);
    return self;
}

CX_CLASS(Rect) { CX_BASE(Shape); double w, h; };
static double Rect_area(Shape *s) { CX_SELF(Rect, s); return self->w * self->h; }
static void Rect_destroy(Shape *s) { printf("  ~Rect\n"); Shape_fini(s); }
static const Shape_vtbl rect_vt = { Rect_area, Shape_name, Rect_destroy };
static Rect *Rect_init(Rect *self, int id, double w, double h)
{
    self->base.vptr = &rect_vt;
    self->base.id = id;
    self->w = w;
    self->h = h;
    printf("  Rect %d\n", id);
    return self;
}

/* ---- RAII ---- */
CX_CLASS(Guard) { const char *what; };
static Guard *Guard_init(Guard *self, const char *what) { self->what = what; printf("  enter %s\n", what); return self; }
static void Guard_fini(Guard *self) { printf("  leave %s\n", self->what); }

static int guarded(int n)
{
    CX_SCOPED(Guard, g, "outer");
    for (int i = 0; i < n; i++) {
        CX_SCOPED(Guard, inner, "loop");
        if (i == 1) continue;
        if (i == 2) return i * 10;
    }
    return -1;
}

/* ---- templates ---- */
typedef const char *cstr;
CX_VECTOR_DEFINE(int)
CX_VECTOR_DEFINE(cstr)

/* ---- overloading ---- */
static void show_int(int x) { printf("int %d\n", x); }
static void show_double(double x) { printf("double %.2f\n", x); }
static void show_str(const char *x) { printf("str %s\n", x); }
#define show(x) CX_OVERLOAD(x, int: show_int, double: show_double, char *: show_str, const char *: show_str)(x)

/* ---- exceptions ---- */
static int depth = 0;
static void risky(int n)
{
    depth++;
    if (n > 2) CX_THROW(n, "too big");
    printf("  risky %d ok\n", n);
}

static int nested(int n)
{
    volatile int stage = 0;
    CX_TRY {
        stage = 1;
        CX_TRY {
            risky(n);
            stage = 2;
        } CX_CATCH(e) {
            printf("  inner caught %d (%s), rethrow\n", e, cx_what());
            CX_RETHROW(e + 100);
        } CX_END_TRY;
    } CX_CATCH(e) {
        printf("  outer caught %d after stage %d\n", e, stage);
        return e;
    } CX_END_TRY;
    return 0;
}

static int early(int n)
{
    CX_TRY {
        if (n == 0) { CX_LEAVE_TRY; return 7; }   /* unregisters first */
        risky(n);
    } CX_CATCH(e) {
        return -e;
    } CX_END_TRY;
    return 0;
}

/* ---- namespaces ---- */
static int CX_NS(geo, twice)(int x) { return 2 * x; }

int main()
{
    printf("shapes\n");
    Shape *shapes[2];
    shapes[0] = CX_UPCAST(Shape, CX_NEW(Circle, 1, 1.0));
    shapes[1] = CX_UPCAST(Shape, CX_NEW(Rect, 2, 2.0, 3.0));
    CX_VCALL_AS(Circle, Shape, shapes[0], grow, 1.0);
    for (int i = 0; i < 2; i++)
        printf("%s %d area %.1f\n", CX_VCALL(Shape, shapes[i], name), shapes[i]->id,
               CX_VCALL(Shape, shapes[i], area));
    Circle *c = CX_DOWNCAST(Circle, shapes[0]);
    printf("container %d\n", CX_CONTAINER_OF(&c->r, Circle, r) == c);
    for (int i = 0; i < 2; i++) CX_DELETE_V(Shape, shapes[i]);
    Circle *none = 0;
    CX_DELETE(Circle, none);

    printf("raii\n");
    printf("guarded %d\n", guarded(5));
    {
        char *buf CX_AUTOFREE = malloc(8);
        strcpy(buf, "auto");
        printf("  buf %s\n", buf);
    }

    printf("templates\n");
    cx_vec(int) v = {0};
    for (int i = 1; i <= 6; i++) cx_vec_push(int, &v, i * i);
    int sum = 0;
    cx_vec_each(int, it, &v) sum += *it;
    cx_vec(cstr) words = {0};
    cx_vec_push(cstr, &words, "alpha");
    cx_vec_push(cstr, &words, "beta");
    printf("vec %zu %d %d %s\n", v.len, cx_vec_at(&v, 5), sum, cx_vec_at(&words, 1));
    cx_vec_free(int, &v);
    cx_vec_free(cstr, &words);
    int a = 3, b = 9;
    double x = 2.5;
    cx_swap(a, b);
    printf("generic %d %d %.1f %d %d\n", cx_max(a, b), cx_min(a, b), cx_max(x, 1.0), a, b);

    printf("overload\n");
    show(7);
    show(1.5);
    show("hi");

    printf("exceptions\n");
    printf("nested(1) = %d\n", nested(1));
    printf("nested(5) = %d\n", nested(5));
    printf("depth %d\n", depth);
    printf("early %d\n", early(0));
    printf("after early %d\n", nested(9));

    printf("ns %d\n", CX_NS(geo, twice)(21));
    return 0;
}
