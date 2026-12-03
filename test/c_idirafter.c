/* -idirafter DIR: searched after the compiler's own headers. DIR's bogus
   stdint.h must not win; extra/quirks.h, found nowhere else, still must. */
#include <stdint.h>
#include <stdio.h>
#include <extra/quirks.h>
int main(void) { uint32_t q = QUIRK_ID; printf("%u\n", (unsigned)q); return 0; }
