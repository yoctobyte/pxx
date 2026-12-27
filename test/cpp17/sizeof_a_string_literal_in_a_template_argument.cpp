#include <cstdio>
// sizeof a string literal as a template argument (clang ItaniumMangle.cpp:
// SmallString<sizeof ("_GUID_12345678_1234_1234_1234_1234567890ab")> GUID;)
template <unsigned N> struct SS { char b[N]; unsigned cap() const { return N; } };
int main() {
  SS<sizeof("_GUID_12345678_1234_1234_1234_1234567890ab")> g;
  std::printf("%u %zu\n", g.cap(), sizeof(g));
}
