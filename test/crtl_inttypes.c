/* SPDX-License-Identifier: Zlib */
/* <inttypes.h> completeness: the PRI/SCN macros must exist AND carry the length
   modifier that matches our own <stdint.h> (see the header's note — glibc's
   table disagrees and copying it would be silently wrong).

   Deliberately printf-free: it checks the macro STRINGS with strcmp and exits
   42, the convention the other crtl_*.c tests use. That is not squeamishness —
   a wrong length modifier is a varargs bug, so a printf-based check would be
   testing the bug with the bug. Comparing the strings tests the actual claim.

   Returns 42 on success, 1..N identifying the first failing group.

   The 64-bit, LEAST64, FAST64 and MAX groups follow the data model, as
   glibc's do: on LP64 (x86-64, aarch64 Linux) int64_t and intmax_t are long
   and the modifier is "l"; on ILP32 and LLP64 they are long long, "ll".
   W64 below is that modifier, so the test asserts the same table on every
   target. bug-crtl-int64-t-is-long-long-where-glibc-lp64-uses-long */

#include <inttypes.h>
#include <string.h>

#ifdef __LP64__
#define W64 "l"
#else
#define W64 "ll"
#endif

int main(void) {
  /* 64-bit: int64_t is long on LP64, long long elsewhere */
  if (strcmp(PRId64, W64 "d") || strcmp(PRIu64, W64 "u") ||
      strcmp(PRIx64, W64 "x") || strcmp(PRIX64, W64 "X") ||
      strcmp(PRIo64, W64 "o") || strcmp(PRIi64, W64 "i")) return 1;
  if (strcmp(SCNd64, W64 "d") || strcmp(SCNu64, W64 "u") || strcmp(SCNx64, W64 "x")) return 2;

  /* 32/16/8-bit printing promotes to int; scanning must state the width */
  if (strcmp(PRId32, "d") || strcmp(PRIu16, "u") || strcmp(PRIx8, "x")) return 3;
  if (strcmp(SCNd8, "hhd") || strcmp(SCNd16, "hd") || strcmp(SCNd32, "d")) return 4;
  if (strcmp(SCNu8, "hhu") || strcmp(SCNx16, "hx")) return 5;

  /* int_least32_t is int; int_least64_t is int64_t */
  if (strcmp(PRIdLEAST32, "d") || strcmp(PRIdLEAST64, W64 "d")) return 6;
  if (strcmp(SCNdLEAST16, "hd") || strcmp(SCNdLEAST64, W64 "d")) return 7;

  /* int_fast16_t / int_fast32_t are LONG in our stdint.h, not int */
  if (strcmp(PRIdFAST16, "ld") || strcmp(PRIdFAST32, "ld") ||
      strcmp(PRIuFAST32, "lu")) return 8;
  if (strcmp(SCNdFAST16, "ld") || strcmp(SCNdFAST32, "ld")) return 9;
  if (strcmp(PRIdFAST8, "d") || strcmp(SCNdFAST8, "hhd")) return 10;
  if (strcmp(PRIdFAST64, W64 "d")) return 11;

  /* intptr_t is long */
  if (strcmp(PRIdPTR, "ld") || strcmp(PRIuPTR, "lu") || strcmp(PRIxPTR, "lx") ||
      strcmp(PRIXPTR, "lX") || strcmp(PRIiPTR, "li") || strcmp(PRIoPTR, "lo")) return 12;
  if (strcmp(SCNdPTR, "ld") || strcmp(SCNxPTR, "lx")) return 13;

  /* intmax_t is int64_t */
  if (strcmp(PRIdMAX, W64 "d") || strcmp(PRIuMAX, W64 "u") || strcmp(PRIxMAX, W64 "x") ||
      strcmp(PRIXMAX, W64 "X") || strcmp(PRIiMAX, W64 "i") || strcmp(PRIoMAX, W64 "o")) return 14;
  if (strcmp(SCNdMAX, W64 "d") || strcmp(SCNuMAX, W64 "u")) return 15;

  /* the declared-and-now-implemented functions */
  if (imaxabs((intmax_t)-99) != 99) return 16;
  if (imaxabs((intmax_t)99) != 99) return 17;
  {
    imaxdiv_t q = imaxdiv(17, 5);
    if (q.quot != 3 || q.rem != 2) return 18;
    q = imaxdiv(-17, 5);
    /* C99: truncation toward zero, so -3 remainder -2 */
    if (q.quot != -3 || q.rem != -2) return 19;
  }
  if (strtoimax("-9911", 0, 10) != -9911) return 20;
  if (strtoumax("ff", 0, 16) != 255u) return 21;
  {
    char *end = 0;
    if (strtoimax("42abc", &end, 10) != 42) return 22;
    if (!end || *end != 'a') return 23;
  }
  return 42;
}
