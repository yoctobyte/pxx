/* __builtin_ forms of library functions, no header */
/* gcc's library builtins with no header at all, and the static ones */
static char a[64] = "abcabc", b[64] = "bc", buf[64];
static void show(const char *n, long v) { __builtin_printf("%s %ld\n", n, v); }
int main(int c, char **v) {
  double d = 1.5; unsigned u; unsigned long ul; unsigned long long ull; char *p;
  if (c > 5) __builtin_trap();
  if (c > 6) __builtin__exit(3);
  __builtin___clear_cache(buf, buf + sizeof buf);
  __builtin_puts("puts"); __builtin_putchar('p'); __builtin_putchar(10);
  __builtin_sprintf(buf, "%d-%s", 42, "x"); show(buf, 0);
  show("snprintf", __builtin_snprintf(buf, 4, "%d", 123456)); show(buf, 0);
  p = __builtin_malloc(5); p = __builtin_realloc(p, 100); __builtin_strcpy(p, "re"); show(p, 0); __builtin_free(p);
  show("strstr", __builtin_strstr(a, b) - a); show("strpbrk", __builtin_strpbrk(a, b) - a);
  show("strspn", __builtin_strspn(a, "ab")); show("strcspn", __builtin_strcspn(a, "c"));
  show(__builtin_strdup(a), 1); show(__builtin_strndup(a, 2), 1);
  show("stpcpy", __builtin_stpcpy(buf, "four") - buf); show("mempcpy", (char *)__builtin_mempcpy(buf, a, 3) - buf); show(buf, 1);
  __builtin_strncat(buf, "zzz", 2); show(buf, 2);
  show("casecmp", __builtin_strcasecmp("AbC", "aBc")); show("ncasecmp", __builtin_strncasecmp("AbX", "aBc", 2));
  show("bcmp", __builtin_bcmp(a, a + 3, 3) == 0); show("bcmp", __builtin_bcmp(a, b, 2) != 0);
  __builtin_bcopy(buf, buf + 1, 4); show(buf, 3); __builtin_bzero(buf + 2, 3); show(buf, 4);
  show("index", __builtin_index(a, 'b') - a); show("rindex", __builtin_rindex(a, 'b') - a); show("rindex0", __builtin_rindex(a, 'q') == 0);
  show("strnlen", __builtin_strnlen(a, 4));
  show("ctype", !!__builtin_isdigit('5') + 2 * !!__builtin_isalpha('5') + 4 * !!__builtin_isspace(' ') + 8 * !!__builtin_isxdigit('g'));
  show("toupper", __builtin_toupper('q')); show("tolower", __builtin_tolower('Q'));
  show("clrsb", __builtin_clrsb(0)); show("clrsb", __builtin_clrsb(-1)); show("clrsb", __builtin_clrsb(c + 4)); show("clrsb", __builtin_clrsb((-2147483647 - 1)));
  show("clrsbll", __builtin_clrsbll(-300)); show("clrsbll", __builtin_clrsbll(0));
  show("powi", (long)(__builtin_powi(d, 5) * 1000)); show("powi", (long)(__builtin_powi(2.0, -3) * 1000)); show("powif", (long)__builtin_powif(3.0f, 4));
  show("expect", __builtin_expect_with_probability(c, 1, 0.9)); show("spec", __builtin_speculation_safe_value(c));
  { int index = 3; show("local", index + (int)(__builtin_index(a, 'c') - a)); }
  return 0;
}
