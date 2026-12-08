// The C++17 parser (compiler/cxx_parse*.inc): declarations, declarators,
// classes, templates, expressions, statements. `--cxx17-ast` prints every
// declaration with its type and every function body as an s-expression;
// parse_basics.expected is that output.
namespace geo {
    struct Pt { int x, y; };
    int (*fp)(int, char);
    int (&ref_arr)[3] = *(int (*)[3])nullptr;
    const char *const names[2] = { "a", "b" };
    typedef unsigned long size_type;
    using pair_fn = void (*)(Pt &, Pt &&);
    enum Color { Red, Green = 5, Blue };
    enum class Dir : unsigned char { N, S };
}

namespace geo {
    inline namespace v1 { int version() { return 1; } }
}

class Shape {
public:
    Shape(int id) : id_(id), tag{ 'x' } {}
    virtual ~Shape() = default;
    virtual double area() const = 0;
    int id() const { return id_ + later; }
    static int count;
    Shape &operator=(const Shape &) = delete;
    explicit operator bool() const { return id_ != 0; }
private:
    int id_;
    char tag;
    int later = 2;
    unsigned flags : 3;
};

int Shape::count = 0;

struct Circle final : public Shape {
    double r;
    Circle(double r) : Shape(1), r(r) {}
    double area() const override { return 3.0 * r * r; }
};

template <typename T, int N = 4>
struct Array {
    T data[N];
    T &operator[](unsigned long i) { return data[i]; }
    static constexpr int size() { return N; }
};

template <>
struct Array<bool, 1> { unsigned char bits; };

template <class T>
T maxOf(T a, T b) { return a > b ? a : b; }

template <typename... Ts>
int sum(Ts... xs) { return (xs + ... + 0); }

int vexing(int x) {
    int a(5), b{6}, c = 7;
    Array<int, 3> arr;
    arr[0] = a << 2 >> 1;
    long n = sizeof(Array<int>) + sizeof a;
    auto f = [&, c](int k) mutable -> int { return k + c + a; };
    for (int i = 0; i < 3; ++i) arr[i] = f(i);
    for (auto &v : arr.data) v *= 2;
    if constexpr (sizeof(int) == 4) { n++; }
    if (int y = x * 2; y > 3) return y;
    switch (x) { case 1: return -1; default: break; }
    Shape *s = new Circle(2.0);
    delete s;
    unsigned u = static_cast<unsigned>(x) | 0x10u;
    return maxOf<int>(a, b) + sum(1, 2, 3) + (int)n + (u > 3 ? 1 : 0);
}
