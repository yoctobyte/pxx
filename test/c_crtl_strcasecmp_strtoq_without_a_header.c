/* strcasecmp, strncasecmp, strtoq and strtouq declared by the program itself,
   with no header, as FreeBSD's libkern does (Rainyday's GPU drivers): crtl
   must have linkable definitions. feature-crtl-strcasecmp-strtoq-linkable */
int strcasecmp(const char *, const char *);
int strncasecmp(const char *, const char *, unsigned long);
long long strtoq(const char *, char **, int);
unsigned long long strtouq(const char *, char **, int);
int printf(const char *, ...);
int main(void) {
  char *e;
  printf("%d %d %d\n", strcasecmp("HeLLo", "hello") == 0, strcasecmp("a", "B") < 0, strncasecmp("ABCx", "abcy", 3));
  printf("%lld %llu ", strtoq("-0x10", &e, 0), strtouq("777", &e, 8));
  printf("[%s]\n", e);
  return 0;
}
