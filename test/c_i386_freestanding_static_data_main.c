/* gcc -m32 half of c_i386_freestanding_static_data: the extern definitions and main. */
#include <stdio.h>
int ext_var = 1000;
int ext_fn(int v) { return v + 7; }
int probe(int);
int main(void) { for (int k = 0; k <= 6; k++) printf("%d ", probe(k)); printf("\n"); return 0; }
