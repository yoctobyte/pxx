// C++ frontend: class templates, instantiated by substitution -- type and
// non-type parameters, a default argument, out-of-class member definitions,
// the class's own name inside it, nested template-ids closed by ">>",
// a template whose member is another instance, instances as parameters and
// return values. Equal to g++.
// feature-cpp-a-cfront-style-cpp-frontend-lowered-to-c
#include <stdio.h>

template <class T, int N = 4>
class Stack {
public:
    T items[N];
    int top;
    Stack() : top(0) {}
    bool push(T v);
    T pop() { return items[--top]; }
    bool empty() const { return top == 0; }
    int capacity() const { return N; }
    Stack(const Stack &o) : top(o.top) { for (int i = 0; i < top; i++) items[i] = o.items[i]; printf("  copy stack\n"); }
};

template <class T, int N>
bool Stack<T, N>::push(T v)
{
    if (top == N) return false;
    items[top++] = v;
    return true;
}

template <typename A, typename B>
struct Pair {
    A first;
    B second;
    Pair(A a, B b) : first(a), second(b) {}
    B getSecond() const { return second; }
};

template <class T>
class Box {
public:
    T value;
    Box(T v) : value(v) {}
    T get() const { return value; }
};

template <class T>
class Holder {
public:
    Box<T> inner;
    Holder(T v) : inner(v) {}
    T twice() const { return inner.get() + inner.get(); }
};

static int drain(Stack<int> s)
{
    int sum = 0;
    while (!s.empty()) sum += s.pop();
    return sum;
}

static Pair<int, double> make(int a)
{
    return Pair<int, double>(a, a * 1.5);
}

int main()
{
    Stack<int> si;
    for (int i = 1; i <= 5; i++)
        printf("push %d -> %d\n", i, (int)si.push(i * 10));
    printf("capacity %d\n", si.capacity());
    printf("drain %d\n", drain(si));
    printf("still %d\n", si.pop());

    Stack<const char *, 2> ss;
    ss.push("x");
    ss.push("y");
    const char *top = ss.pop();
    printf("strings %s %s cap %d\n", top, ss.pop(), ss.capacity());

    Pair<int, double> p = make(4);
    printf("pair %d %.2f\n", p.first, p.getSecond());

    Pair<Box<int>, Box<char>> pb(Box<int>(7), Box<char>('q'));
    printf("nested %d %c\n", pb.first.get(), pb.second.get());

    Holder<long> h(21);
    printf("holder %ld\n", h.twice());
    return 0;
}
