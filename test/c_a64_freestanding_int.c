/* aarch64 --freestanding: an object (function sections, R_AARCH64_CALL26) whose
   integer code -- struct copy, zeroing loop, a returned 72-byte struct -- uses
   no FP/SIMD register. feature-aarch64-kernel-mode-codegen */
struct big { long a[9]; };
void cp(struct big *d, const struct big *s) { *d = *s; }
void z(char *p) { for (int i = 0; i < 64; i++) p[i] = 0; }
long mix(long a, long b) { return a * b + (a >> 3) - b / 7; }
struct big ret(long x) { struct big b = {0}; b.a[3] = x; return b; }
