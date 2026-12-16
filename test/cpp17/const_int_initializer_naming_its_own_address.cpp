// doctest registers each test with `static const int v = consume(&v, ...)`.
// Trying to fold v's initializer evaluated the call's arguments, &v asked
// for v's initializer again, and the compiler's stack overflowed. A
// variable is not usable in a constant expression inside its own
// initializer: v is initialised at start-up, by the call.
#include <cstdio>
static int registered = 0;
static int reg(int id) { registered += id; return id; }
namespace detail { static constexpr int consume(const int *, int) noexcept { return 0; } }
static constexpr int pick(const int *, int v) noexcept { return v; }
#define ANON(n) anon_##n
#define REGISTER(n, id) static const int ANON(n) = detail::consume(&ANON(n), reg(id));
REGISTER(1, 10)
REGISTER(2, 20)
static const int self_ref = pick(&self_ref, 7);
int main()
{
  std::printf("%d %d %d %d\n", registered, anon_1, anon_2, self_ref);
  return registered == 30 ? 0 : 1;
}
