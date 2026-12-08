// The g++ oracle for cxx_traits.pas: gcc's type-trait builtins, as
// libstdc++ 15's <type_traits> uses them, over a set of types. Prints
// `trait type value` lines, then __underlying_type results as the
// mangled name of a function taking the type.
#include <cstdio>
struct S { int m; void f(); };
enum E { e1 = 1 };
enum class EC : short { a };
union Un { int i; float f; };
struct Empty {};
struct Poly { virtual void f(); };
struct Abs { virtual void f() = 0; };
struct Fin final {};
struct Base { int b; };
struct Der : Base { int x; };
struct NonTriv { NonTriv(); };
struct UserCopy { UserCopy(const UserCopy &); };
struct VDtor { virtual ~VDtor(); };
struct Agg { int a; double b; };
struct Priv { private: int a; };
struct Mixed { public: int a; private: int b; };
struct DelCopy { DelCopy(const DelCopy &) = delete; };
struct DefCtor { DefCtor() = default; int x; };
struct PubB : Empty {};
struct Mem { Base b; };
typedef int A3[3];
typedef int AU[];
typedef void Fn(int);
typedef int S::*MP;
typedef void (S::*MFP)();

#define U(tr, T, n) printf("%s %s %d\n", #tr, n, (int)tr(T));
#define ALL(T, n) U(__is_enum, T, n) U(__is_union, T, n) U(__is_class, T, n) U(__is_reference, T, n) \
  U(__is_pointer, T, n) U(__is_array, T, n) U(__is_function, T, n) U(__is_member_pointer, T, n) \
  U(__is_member_function_pointer, T, n) U(__is_member_object_pointer, T, n) U(__is_object, T, n) \
  U(__is_const, T, n) U(__is_volatile, T, n) U(__is_scoped_enum, T, n) U(__is_bounded_array, T, n) \
  U(__is_unbounded_array, T, n)
#define CLS(T, n) ALL(T, n) U(__is_empty, T, n) U(__is_polymorphic, T, n) U(__is_abstract, T, n) \
  U(__is_final, T, n) U(__has_virtual_destructor, T, n) U(__is_aggregate, T, n) \
  U(__is_standard_layout, T, n) U(__is_trivial, T, n) U(__is_trivially_copyable, T, n) U(__is_pod, T, n)
#define B(tr, T1, T2, n) printf("%s %s %d\n", #tr, n, (int)tr(T1, T2));

template <class T> void ut(T) {}
int main() {
  CLS(int, "int") CLS(const int, "const_int") CLS(volatile int, "volatile_int") CLS(int *, "int_ptr")
  ALL(int &, "int_lref") ALL(int &&, "int_rref") CLS(A3, "int_arr3") ALL(AU, "int_arr")
  ALL(Fn, "fn") CLS(MP, "memptr") CLS(MFP, "memfnptr") CLS(E, "E") CLS(EC, "EC") CLS(Un, "Un")
  CLS(Empty, "Empty") CLS(Poly, "Poly") CLS(Abs, "Abs") CLS(Fin, "Fin") CLS(Base, "Base") CLS(Der, "Der")
  CLS(NonTriv, "NonTriv") CLS(UserCopy, "UserCopy") CLS(VDtor, "VDtor") CLS(Agg, "Agg") CLS(Priv, "Priv")
  CLS(Mixed, "Mixed") CLS(DelCopy, "DelCopy") CLS(DefCtor, "DefCtor") CLS(PubB, "PubB") CLS(Mem, "Mem")
  ALL(void, "void")
  B(__is_same, int, int, "int,int") B(__is_same, int, const int, "int,const_int") B(__is_same, E, int, "E,int")
  B(__is_base_of, Base, Der, "Base,Der") B(__is_base_of, Der, Base, "Der,Base") B(__is_base_of, Base, Base, "Base,Base")
  B(__is_base_of, Empty, PubB, "Empty,PubB") B(__is_base_of, int, int, "int,int")
  B(__is_convertible, int, long, "int,long") B(__is_convertible, Der *, Base *, "Der_ptr,Base_ptr")
  B(__is_convertible, Base *, Der *, "Base_ptr,Der_ptr") B(__is_convertible, E, int, "E,int")
  B(__is_convertible, int, E, "int,E") B(__is_convertible, EC, int, "EC,int") B(__is_convertible, int *, void *, "int_ptr,void_ptr")
  B(__is_convertible, Der, Base, "Der,Base") B(__is_convertible, int, int &, "int,int_lref")
  B(__is_convertible, int, const int &, "int,const_int_lref") B(__is_convertible, const char *, bool, "const_char_ptr,bool")
}
void uts() { ut<__underlying_type(E)>(0); ut<__underlying_type(EC)>(0); }
