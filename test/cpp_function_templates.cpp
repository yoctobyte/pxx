// C++ frontend: function templates -- arguments deduced from `T`, `T *`,
// `const T &` and `X<T>`, explicit arguments, a default template argument,
// recursion, a template that names a class template only inside its body,
// one instance per distinct argument list. Equal to g++.
// feature-cpp-a-cfront-style-cpp-frontend-lowered-to-c
#include <stdio.h>

template <class T>
T biggest(T a, T b) { return a > b ? a : b; }

template <typename T>
void swapIn(T *a, T *b) { T t = *a; *a = *b; *b = t; }

template <class T>
int countIf(const T *v, int n, const T &limit)
{
    int c = 0;
    for (int i = 0; i < n; i++)
        if (v[i] > limit) c++;
    return c;
}

template <class T>
struct Box {
    T value;
    Box(T v) : value(v) {}
};

template <class T>
T unbox(const Box<T> &b) { return b.value; }

template <class T>
Box<T> boxTwice(T v) { return Box<T>(v + v); }

template <class T, int Scale = 10>
T scaled(T v) { return v * Scale; }

template <class T>
T power(T base, int e) { return e == 0 ? 1 : base * power(base, e - 1); }

int main()
{
    printf("biggest %d %.1f %c\n", biggest(3, 9), biggest(2.5, -1.0), biggest('a', 'z'));
    int x = 1, y = 2;
    swapIn(&x, &y);
    double p = 1.5, q = 2.5;
    swapIn(&p, &q);
    printf("swap %d %d %.1f %.1f\n", x, y, p, q);
    int vals[5] = {4, 8, 15, 16, 23};
    printf("countIf %d\n", countIf(vals, 5, 10));
    Box<long> bl(77);
    printf("unbox %ld\n", unbox(bl));
    printf("boxTwice %d\n", boxTwice(21).value);
    printf("explicit %d %.2f\n", biggest<int>(7, 3), biggest<double>(1.25, 0.5));
    printf("scaled %d %d\n", scaled(4), scaled<int, 3>(4));
    printf("power %d %.3f\n", power(3, 4), power(0.5, 3));
    return 0;
}
