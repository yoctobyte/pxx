// An alias template-id over decltype, outside every template, used as a
// template argument: `same<B, ...>` with `using B = rr<decltype ((c))>`,
// rr an alias for typename rm<T>::type, stayed dependent ("a dependent
// name outside a template instantiation"). fmt's FMT_STRING has
// char_type = remove_cvref_t<decltype (s[0])> in a lambda-local struct,
// whose explicit conversion to basic_string_view<char_type> then had no
// viable constructor.
extern "C" int printf (const char *, ...);
template <typename T> struct rm { using type = T; };
template <typename T> struct rm<T &> { using type = T; };
template <typename T> struct rm<const T> { using type = T; };
template <typename T, typename U> struct same { static const int value = 0; };
template <typename T> struct same<T, T> { static const int value = 1; };
template <typename T> using rr = typename rm<T>::type;
template <typename T> using rcr = typename rm<typename rm<T>::type>::type;
using B = rr<decltype ("ab{}"[0])>;
const char c = 0;
using C = rr<decltype ((c))>;
template <typename Ch> struct sv { const Ch *p; unsigned long n; constexpr sv (const Ch *q, unsigned long m) : p (q), n (m) {} };
template <typename Ch, unsigned long N> constexpr sv<Ch> view (const Ch (&s)[N]) { return {s, N - 1}; }
int main () {
  auto a = [] {
    struct S { using char_type = rcr<decltype ("ab{}"[0])>; constexpr explicit operator sv<char_type> () const { return view<char_type> ("ab{}"); } };
    return S ();
  }();
  auto w = sv<char> (a);
  printf ("%d %d %d %d\n", same<B, const char>::value, same<C, const char>::value, same<rcr<decltype ((c))>, char>::value, (int) w.n);
}
