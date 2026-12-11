// the header half of global_init_in_definition_order.cpp: constants a header defines
#include <cstdint>
class wib {
public:
  constexpr wib ();
  constexpr wib (uint64_t l);
  constexpr wib (uint64_t l, uint64_t h);
  constexpr wib operator & (wib) const;
  constexpr wib operator | (wib) const;
  inline bool operator != (wib) const;
  uint64_t low, high;
};
constexpr wib::wib () : low (0), high (0) {}
constexpr wib::wib (uint64_t l) : low (l), high (0) {}
constexpr wib::wib (uint64_t l, uint64_t h) : low (l), high (h) {}
constexpr wib wib::operator & (wib b) const { return wib (low & b.low, high & b.high); }
constexpr wib wib::operator | (wib b) const { return wib (low | b.low, high | b.high); }
inline bool wib::operator != (wib b) const { return low != b.low || high != b.high; }
#define DEF_PTA(NAME, N) constexpr wib PTA_ ## NAME = ((N) < 64) ? wib (1ULL << (N)) : wib (0, 1ULL << ((N) - 64));
DEF_PTA (3DNOW, 0)
DEF_PTA (64BIT, 1)
DEF_PTA (HI, 67)
constexpr wib PTA_BASE = PTA_64BIT | PTA_3DNOW | PTA_HI;
constexpr wib PTA_MORE = PTA_BASE | wib (4);
enum proc { P0, P1 };
struct pta {
  const char *const name;
  const enum proc processor;
  const wib flags;
  const int model;
};
extern const pta tab[];
