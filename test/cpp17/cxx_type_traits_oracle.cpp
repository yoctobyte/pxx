// The g++ oracle for cxx_type_traits.pas: gcc's type-yielding trait
// builtins. Each line is `trait operand expected 1|0`, which is
// __is_same(trait(operand), expected) with g++'s own builtins; the
// last lines are __is_const / __is_volatile on arrays (cv on the element).
#include <cstdio>
typedef void fn();
typedef void fnc() const;
typedef void fnr() &;
typedef int arr3[3];
typedef int arr[];
typedef const int carr3[3];
#define T(tr, op, n, ex, en) printf("%s %s %s %d\n", #tr, n, en, (int)__is_same(tr(op), ex));
int main() {
  T(__add_pointer, int, "int", int *, "int_ptr")
  T(__add_pointer, int &, "int_lref", int *, "int_ptr")
  T(__add_pointer, int &&, "int_rref", int *, "int_ptr")
  T(__add_pointer, void, "void", void *, "void_ptr")
  T(__add_pointer, const void, "const_void", const void *, "const_void_ptr")
  T(__add_pointer, fn, "fn", fn *, "fn_ptr")
  T(__add_pointer, fnc, "fn_const", fnc, "fn_const")
  T(__add_pointer, fnr, "fn_lrefq", fnr, "fn_lrefq")
  T(__add_lvalue_reference, int, "int", int &, "int_lref")
  T(__add_lvalue_reference, int &, "int_lref", int &, "int_lref")
  T(__add_lvalue_reference, int &&, "int_rref", int &, "int_lref")
  T(__add_lvalue_reference, void, "void", void, "void")
  T(__add_lvalue_reference, const void, "const_void", const void, "const_void")
  T(__add_lvalue_reference, fn, "fn", fn &, "fn_lref")
  T(__add_lvalue_reference, fnc, "fn_const", fnc, "fn_const")
  T(__add_lvalue_reference, fnr, "fn_lrefq", fnr, "fn_lrefq")
  T(__add_rvalue_reference, int, "int", int &&, "int_rref")
  T(__add_rvalue_reference, int &, "int_lref", int &, "int_lref")
  T(__add_rvalue_reference, int &&, "int_rref", int &&, "int_rref")
  T(__add_rvalue_reference, void, "void", void, "void")
  T(__add_rvalue_reference, fn, "fn", fn &&, "fn_rref")
  T(__add_rvalue_reference, fnc, "fn_const", fnc, "fn_const")
  T(__remove_cv, const volatile int, "cv_int", int, "int")
  T(__remove_cv, const int &, "const_int_lref", const int &, "const_int_lref")
  T(__remove_cv, carr3, "const_int_arr3", arr3, "int_arr3")
  T(__remove_reference, const int &, "const_int_lref", const int, "const_int")
  T(__remove_cvref, const int &&, "const_int_rref", int, "int")
  T(__remove_pointer, int *const, "int_ptr_const", int, "int")
  T(__remove_pointer, int, "int", int, "int")
  T(__remove_extent, int[2][3], "int_arr2_3", int[3], "int_arr3")
  T(__remove_all_extents, int[2][3], "int_arr2_3", int, "int")
  T(__remove_extent, arr, "int_arr", int, "int")
  T(__decay, const int &, "const_int_lref", int, "int")
  T(__decay, carr3, "const_int_arr3", const int *, "const_int_ptr")
  T(__decay, fn, "fn", fn *, "fn_ptr")
  T(__decay, fn &, "fn_lref", fn *, "fn_ptr")
  printf("__is_const const_int_arr3 - %d\n", (int)__is_const(carr3));
  printf("__is_volatile const_int_arr3 - %d\n", (int)__is_volatile(carr3));
  printf("__is_const int_arr3 - %d\n", (int)__is_const(arr3));
}
