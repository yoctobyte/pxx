// gcc vec.h shapes (reduced by pxx2, 34 census files): pop() defined out of
// line in two partial specializations, its return type spelled
// typename vec<...>::pop_ret_type there and pop_ret_type in the class.
#include <stdio.h>
#include <stddef.h>
#include <type_traits>
struct vl_embed {};
struct vl_ptr {};
struct va_heap {};
template <typename T, typename A = va_heap, typename L = vl_ptr> struct vec {};
template <typename T, typename A> struct vec<T, A, vl_embed> {
  unsigned num;
  T data[8];
  using pop_ret_type = typename std::conditional<std::is_trivially_destructible<T>::value, T &, void>::type;
  pop_ret_type pop(void);
};
template <typename T> struct vec<T, va_heap, vl_ptr> {
  vec<T, va_heap, vl_embed> *m_vec;
  using pop_ret_type = typename std::conditional<std::is_trivially_destructible<T>::value, T &, void>::type;
  pop_ret_type pop(void);
};
template <typename T, typename A>
inline typename vec<T, A, vl_embed>::pop_ret_type vec<T, A, vl_embed>::pop(void) {
  T &last = data[--num];
  return static_cast<pop_ret_type>(last);
}
template <typename T>
inline typename vec<T, va_heap, vl_ptr>::pop_ret_type vec<T, va_heap, vl_ptr>::pop(void) {
  return m_vec->pop();
}
template <typename T, size_t N = 0> class auto_vec;
template <typename T, size_t N> class auto_vec : public vec<T, va_heap> {
public:
  auto_vec() { m_auto.num = 0; this->m_vec = &m_auto; }
private:
  vec<T, va_heap, vl_embed> m_auto;
  unsigned char m_data[sizeof(T) * N];
};
template <typename T> class auto_vec<T, 0> : public vec<T, va_heap> {
public:
  vec<T, va_heap, vl_embed> store;
  auto_vec() { store.num = 0; this->m_vec = &store; }
};
int main() {
  auto_vec<int, 4> a;
  auto_vec<int> b;
  a.m_vec->data[0] = 7; a.m_vec->num = 1;
  b.m_vec->data[0] = 9; b.m_vec->data[1] = 8; b.m_vec->num = 2;
  int x = a.pop();
  int y = (b.pop() & 0xff);
  printf("%d %d %u\n", x, y, b.m_vec->num);
  return 0;
}
