#include <stdio.h>
#include <string.h>
#include <float.h>
#define S(x) #x
#define X(x) S(x)
#ifndef __DATE__
#error no date
#endif
const char *d = __DATE__, *t = __TIME__, *b = __BASE_FILE__;
static double lim[] = { __DBL_MAX__, __DBL_MIN__, __DBL_EPSILON__, __DBL_DENORM_MIN__ };
int main(void) {
  printf("%zu %zu %c%c %c%c\n", sizeof(__DATE__), sizeof(__TIME__), d[3], d[6], t[2], t[5]);
  printf("%s %s\n", strrchr(b, '/') ? strrchr(b, '/') + 1 : b, __FILE_NAME__);
  printf("%d %d %d %d\n", lim[0] == DBL_MAX, lim[1] == DBL_MIN, lim[2] == DBL_EPSILON, lim[3] == DBL_TRUE_MIN);
  printf("%d %d %d\n", __FLT_MAX__ == FLT_MAX, __FLT_MIN__ == FLT_MIN, __FLT_EPSILON__ == FLT_EPSILON);
  printf("%d %d %d\n", __LDBL_MAX__ == LDBL_MAX, __LDBL_MIN__ == LDBL_MIN, __LDBL_EPSILON__ == LDBL_EPSILON);
  printf("%d %d %d %d\n", __DBL_MANT_DIG__, __DBL_MIN_EXP__, __FLT_DIG__, __FLT_MAX_10_EXP__);
  printf("%d %d %d\n", __LDBL_MANT_DIG__ == LDBL_MANT_DIG, __LDBL_MAX_EXP__ == LDBL_MAX_EXP, __DECIMAL_DIG__ == DECIMAL_DIG);
  printf("%d %d %d\n", (int)sizeof(__FLT_MAX__), (int)sizeof(__DBL_MAX__), sizeof(__LDBL_MAX__) == sizeof(long double));
  printf("%s %s %s [%s]\n", X(__linux__), X(__unix__), X(__STDC__), X(__USER_LABEL_PREFIX__));
  printf("%d %d\n", __FLOAT_WORD_ORDER__ == __ORDER_LITTLE_ENDIAN__, __VERSION__[0] != 0);
#if __DBL_MANT_DIG__ == 53 && __FLT_RADIX__ == 2
  puts("if");
#endif
  return 0; }
