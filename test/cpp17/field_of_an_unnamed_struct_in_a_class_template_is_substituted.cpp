#include <cstdio>
#include <cstring>
template <typename T, int A> struct PE {
  using value_type = T;
  value_type value() const { value_type v; std::memcpy(&v, Value.buffer, sizeof v); return v; }
  void set(value_type n) { std::memcpy(Value.buffer, &n, sizeof n); }
private:
  struct {
    alignas(A) char buffer[sizeof(value_type)];
  } Value;
};
struct H { PE<unsigned, 1> a; PE<unsigned long long, 1> b; int after; };
int main() {
  H h; h.after = 5; h.a.set(0x01020304u); h.b.set(0x1112131415161718ull);
  std::printf("%zu %zu %zu %x %llx %d\n", sizeof(PE<unsigned, 1>), sizeof(PE<unsigned long long, 1>), sizeof(H), h.a.value(), h.b.value(), h.after);
}
