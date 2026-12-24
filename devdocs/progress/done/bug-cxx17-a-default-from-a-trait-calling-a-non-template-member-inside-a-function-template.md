# bug: a class template default from a trait that calls a non-template member, inside a function template

Found while fixing llvm PassManagerInternal.h:176 (an enum trait over
`sizeof (check<R> (0))`, fixed). The same shape with a non-template member
in the trait still fails, here and before that fix. g++ prints 7:

    #include <cstdio>
    template <typename R> struct HI { static char f(int); static constexpr bool Value = sizeof(f(0)) == 1; };
    template <typename U, typename R, bool Has = HI<R>::Value> struct Model { int has() { return Has ? 7 : 3; } };
    struct IR {}; struct A { char c; };
    template <typename R> int viaf() { Model<IR, R> m; return m.has(); }
    int main() { std::printf("%d\n", viaf<A>()); }

pxx: "`Has` was not declared" at Model's has(). The default does not fold,
CxtCompleteArgs leaves Model<IR, A> with two arguments, and Has has no
value. With `enum { Value = ... }` it fails the same way. Named at top
level (`Model<IR, A> m;` in main), or `sizeof(R) == 1` as the trait, it
works.

Suspect: the cnkSizeof case in CxeEval (cxx_constexpr.inc). Inside a body
being instantiated (CxiInBody > 0), the operand's type is either sema's
type for the pattern node (which may never have been typed for a class
member's initializer) or a decltype in the body's maps. Check which branch
runs and what t is.

Not seen in a real unit yet.
