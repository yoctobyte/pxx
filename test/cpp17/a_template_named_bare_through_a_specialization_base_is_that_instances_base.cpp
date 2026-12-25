// Inside a class derived from SMV<int, long, 4>, itself derived from
// MV<K, V>, the bare name MV is the injected class name of the indirect
// base MV<int, long> (llvm ScheduleDAGInstrs.cpp's MapVector::operator[]
// in a class derived from SmallMapVector).
#include <cstdio>
template <class K, class V> struct MV { int g = 5; int get(int k) { return g + k; } int geti(const K &k) { return g + k; } };
template <class K, class V, unsigned N> struct SMV : MV<K, V> {};
struct M : public SMV<int, long, 4> {
  int a() { return MV::get(1); }
  int b() { return MV::geti(2); }
  int c() { return MV::g; }
};
struct D : public MV<int, long> { int b() { return MV::geti(3); } };
int main() { M m; D d; std::printf("%d %d %d %d\n", m.a(), m.b(), m.c(), d.b()); }
