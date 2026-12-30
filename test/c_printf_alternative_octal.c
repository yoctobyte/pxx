/* `#` on %o with and without a width, a precision and the 0 flag */
#include <stdio.h>
int main(void) { unsigned v[] = {0, 1, 8, 0150250, 0xffffffffu}; for (int i = 0; i < 5; i++) { unsigned u = v[i]; printf("[%#o][%#10o][%#-10o|][%#010o][%#.0o][%#.3o][%#10.8o][%#010.2o][%.0o][%#lo][%#14llo]\n", u, u, u, u, u, u, u, u, u, (unsigned long)u, (unsigned long long)u); } return 0; }
