// An implicit conversion through a converting constructor with defaulted
// trailing parameters passes those defaults. gcc's sreal has
// `sreal (int64_t sig, int exp = 0)`, and `x / 2` converts 2 through it;
// pxx called the constructor with no exp, so it read a stack word. In
// pxx-built cc1 that made an ASLR-dependent zero divisor in ipa-fnsummary,
// and every input died with "division by zero" unless ASLR was off.
#include <cstdio>
#include <cstdint>

class sreal
{
public:
  sreal () : m_sig (-1), m_exp (-1) { }
  sreal (int64_t sig, int exp = 0, int bias = 100) { m_sig = (int32_t) sig; m_exp = exp + bias; }
  sreal operator/ (const sreal &o) const { return sreal (m_sig / o.m_sig, m_exp - o.m_exp); }
  sreal operator* (const sreal &o) const { return sreal (m_sig * o.m_sig, m_exp + o.m_exp); }
  int sig () const { return m_sig; }
  int ex () const { return m_exp; }
private:
  int32_t m_sig;
  signed int m_exp;
};

static sreal half (const sreal &v) { return v / 2; }
static sreal four () { return 4; }
static int exp_of (sreal v) { return v.ex (); }

int main ()
{
  sreal t (12), p (2);
  sreal a = (t * p) / 2;
  sreal c = 7;
  sreal h = half (t);
  std::printf ("%d %d %d %d %d %d %d %d\n", a.sig (), a.ex (), c.ex (), h.sig (), h.ex (),
               four ().ex (), exp_of (5), (t * 3).ex ());
  return 0;
}
