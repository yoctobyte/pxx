/* the second object of test/c_objects_share_crtl_state.c */
#define _XOPEN_SOURCE 700
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
static void bye(void) { puts("atexit handler from the other object ran"); }
void seed(void) { srand(12345); atexit(bye); }
char *tok1(char *s) { return strtok(s, ","); }
int width_of(wchar_t c) { return wcwidth(c); }
