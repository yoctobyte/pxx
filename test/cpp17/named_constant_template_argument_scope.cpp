// equal to g++: a named constant in a template argument is looked up where the
// argument is written (a typedef in namespace q naming et<QP>), also inside an
// enclosing template-id (gw<et<BIGP>>), and a partial specialization deduces it
#include <stdio.h>
template <typename T> struct tr;
template <int N> struct et { long v; };
template <int N> struct tr <et <N> > { static const int pt = N == 128 ? 2 : 3; static const int n = N; };
template <typename S> struct gw : S {};
template <typename S> struct tr <gw <S> > : tr <S> {};
static const int BIGP = 2048 * 64;
namespace q { static const int QP = 128; typedef et <QP> E2; }
typedef et <BIGP> E;
int main () {
  printf ("%d %d\n", tr <et <BIGP> >::pt, tr <et <BIGP> >::n);
  printf ("%d %d\n", tr <E>::pt, tr <E>::n);
  printf ("%d %d\n", tr <gw <E> >::pt, tr <gw <et <BIGP> > >::n);
  printf ("%d\n", tr <q::E2>::pt);
  return 0;
}
