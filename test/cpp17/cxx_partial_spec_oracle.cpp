// The g++ oracle for cxx_partial_spec.pas: which class template
// specialization each template-id picks. Every specialization declares
// `static void id(...)` with its own parameter list, so the member's
// symbol names both the template-id and the specialization chosen.
// `g++ -c` + nm lists them; A2<int, int> (ambiguous) is left out.
template <class T, class U> struct S { static void id(T, U) {} };
template <class T> struct S<T, T> { static void id(T) {} };
template <class T, class U> struct S<T *, U> { static void id(T, U, int) {} };
template <class T> struct S<T *, T *> { static void id(T, char) {} };
template <> struct S<int, char> { static void id() {} };
template <class... Ts> struct P { static void id(int, int) {} };
template <class H, class... Ts> struct P<H, Ts...> { static void id(H) {} };
template <class H> struct P<H, H> { static void id(H, H, H) {} };
template <int N, class T> struct V { static void id(T) {} };
template <class T> struct V<0, T> { static void id(T, T) {} };
template <class Sg> struct Fn { static void id() {} };
template <class R, class... A> struct Fn<R(A...)> { static void id(R, int) {} };
template <bool B> struct Cb { static void id(int) {} };
template <> struct Cb<true> { static void id() {} };
template <class T, class U> struct A2 {};
template <class T> struct A2<T, int> {};
template <class T> struct A2<int, T> {};
void use() {
  S<long, char>::id(0, 0);
  S<long, long>::id(0);
  S<int *, char>::id(0, 0, 0);
  S<int *, int *>::id(0, 0);
  S<int, char>::id();
  S<int *, long *>::id(0, 0, 0);
  P<>::id(0, 0);
  P<int, char, long>::id(0);
  P<char, char>::id(0, 0, 0);
  V<0, char>::id(0, 0);
  V<3, char>::id(0);
  Fn<int(int, char)>::id(0, 0);
  Fn<int()>::id(0, 0);
  Cb<true>::id();
  Cb<false>::id(0);
}
