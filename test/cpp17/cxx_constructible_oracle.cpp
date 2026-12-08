// The g++ oracle for cxx_constructible.pas: gcc's __is_constructible,
// __is_assignable and their trivially_/nothrow_ forms over a set of types
// and argument lists. Prints `trait type(args) value`. The aliases keep
// `const T&` meaning a reference to const T when T is a pointer.
#include <cstdio>
enum E { e1 };
enum class EC { a };
struct Agg { int a; double b; };
struct Poly { virtual void f(); };
struct Abs { virtual void f() = 0; };
struct Expl { explicit Expl(int); };
struct FromInt { FromInt(int); };
struct MoveOnly { MoveOnly(MoveOnly &&); };
struct PrivCtor { private: PrivCtor(); };
struct NoDef { NoDef(int); };
struct UserCopy { UserCopy(const UserCopy &); };
struct DelCopy { DelCopy(const DelCopy &) = delete; };
struct CopyAssign { CopyAssign &operator=(const CopyAssign &); };
struct DelAssign { DelAssign &operator=(const DelAssign &) = delete; };
struct RefMem { int &r; };
struct ConstMem { const int c; };
struct NoexceptCtor { NoexceptCtor() noexcept; NoexceptCtor(int); };
struct TwoArg { TwoArg(int, double); };
struct HasMem { FromInt m; };

template <class T> using CR = const T &;
template <class T> using RR = T &&;
template <class T> using LR = T &;

#define C(T, n) \
  printf("__is_constructible %s() %d\n", n, (int)__is_constructible(T)); \
  printf("__is_constructible %s(const&) %d\n", n, (int)__is_constructible(T, CR<T>)); \
  printf("__is_constructible %s(&&) %d\n", n, (int)__is_constructible(T, RR<T>)); \
  printf("__is_constructible %s(&) %d\n", n, (int)__is_constructible(T, LR<T>)); \
  printf("__is_constructible %s(int) %d\n", n, (int)__is_constructible(T, int)); \
  printf("__is_constructible %s(int,double) %d\n", n, (int)__is_constructible(T, int, double)); \
  printf("__is_trivially_constructible %s() %d\n", n, (int)__is_trivially_constructible(T)); \
  printf("__is_trivially_constructible %s(const&) %d\n", n, (int)__is_trivially_constructible(T, CR<T>)); \
  printf("__is_trivially_constructible %s(&&) %d\n", n, (int)__is_trivially_constructible(T, RR<T>)); \
  printf("__is_nothrow_constructible %s() %d\n", n, (int)__is_nothrow_constructible(T)); \
  printf("__is_nothrow_constructible %s(int) %d\n", n, (int)__is_nothrow_constructible(T, int)); \
  printf("__is_assignable %s&=const& %d\n", n, (int)__is_assignable(LR<T>, CR<T>)); \
  printf("__is_assignable %s&=&& %d\n", n, (int)__is_assignable(LR<T>, RR<T>)); \
  printf("__is_assignable %s=&& %d\n", n, (int)__is_assignable(T, RR<T>)); \
  printf("__is_assignable %s&=int %d\n", n, (int)__is_assignable(LR<T>, int)); \
  printf("__is_trivially_assignable %s&=const& %d\n", n, (int)__is_trivially_assignable(LR<T>, CR<T>)); \
  printf("__is_nothrow_assignable %s&=const& %d\n", n, (int)__is_nothrow_assignable(LR<T>, CR<T>));

int main() {
  C(int, "int") C(long, "long") C(int *, "int_ptr") C(E, "E") C(EC, "EC") C(Agg, "Agg")
  C(Poly, "Poly") C(Expl, "Expl") C(FromInt, "FromInt") C(MoveOnly, "MoveOnly")
  C(PrivCtor, "PrivCtor") C(NoDef, "NoDef") C(UserCopy, "UserCopy") C(DelCopy, "DelCopy")
  C(CopyAssign, "CopyAssign") C(DelAssign, "DelAssign") C(RefMem, "RefMem") C(ConstMem, "ConstMem")
  C(NoexceptCtor, "NoexceptCtor") C(TwoArg, "TwoArg") C(HasMem, "HasMem")
  printf("__is_constructible Abs() %d\n", (int)__is_constructible(Abs));
  printf("__is_constructible int&(int&) %d\n", (int)__is_constructible(int &, int &));
  printf("__is_constructible int&(int) %d\n", (int)__is_constructible(int &, int));
  printf("__is_constructible const_int&(int) %d\n", (int)__is_constructible(const int &, int));
  printf("__is_constructible int&&(int) %d\n", (int)__is_constructible(int &&, int));
  printf("__is_constructible int[3]() %d\n", (int)__is_constructible(int[3]));
  printf("__is_constructible void() %d\n", (int)__is_constructible(void));
  printf("__is_assignable int=int %d\n", (int)__is_assignable(int, int));
  printf("__is_assignable int&=long %d\n", (int)__is_assignable(int &, long));
  printf("__is_assignable const_int&=int %d\n", (int)__is_assignable(const int &, int));
  printf("__is_assignable int&=E %d\n", (int)__is_assignable(int &, E));
  printf("__is_assignable int&=EC %d\n", (int)__is_assignable(int &, EC));
  printf("__is_assignable E&=int %d\n", (int)__is_assignable(E &, int));
  printf("__is_assignable int_ptr&=int %d\n", (int)__is_assignable(int *&, int));
}
