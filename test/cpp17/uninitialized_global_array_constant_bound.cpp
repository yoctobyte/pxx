// A namespace-scope array with a constant-expression bound and no
// initializer, which this file never uses, is still defined here (gcc
// tree-streamer.cc `unsigned char streamer_mode_table[MAX_MACHINE_MODE];`).
// Its type was never resolved: it was emitted as `unsigned char cxd16_[];`.
// main reaches it through an asm label, as another file would by name.
#include <stdio.h>
enum mode { VOIDm, QIm, HIm, MAX_MODE };
extern unsigned char mode_table[MAX_MODE];
unsigned char mode_table[MAX_MODE];
const int K = 5;
int counts[K * 2];
extern unsigned char seen[MAX_MODE] __asm__ ("mode_table");
extern int seen_counts[10] __asm__ ("counts");
int main () {
  seen[2] = 7; seen_counts[9] = 4;
  printf ("%d %d\n", seen[2] + seen[0], seen_counts[9] + seen_counts[0]);
  return 0;
}
