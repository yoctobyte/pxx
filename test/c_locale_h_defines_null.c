/* <locale.h> alone defines NULL (C 7.11). */
#include <locale.h>
#include <stdio.h>
int main(void) { printf("%d %s\n", NULL == 0, setlocale(LC_ALL, NULL) ? "has-locale" : "none"); return 0; }
