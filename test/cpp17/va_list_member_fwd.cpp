// va_start / va_end in a variadic constructor and member function that pass
// the list on (gcc analyzer's log_scope ctor -> logger::enter_scope(...,
// va_list *), c-format.cc). The C emitter printed the va_list argument with
// its array-to-pointer conversion, so the C stage had no symbol to lower
// va_start on: "invalid symbol in lea".
#include <stdio.h>
#include <stdarg.h>
struct logger {
  char buf[128];
  void enter_scope(const char *name, const char *fmt, va_list *ap) {
    int n = snprintf(buf, sizeof buf, "%s: ", name);
    vsnprintf(buf + n, sizeof buf - n, fmt, *ap);
  }
  void log(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
  }
};
struct log_scope {
  logger *m_logger;
  const char *m_name;
  log_scope(logger *l, const char *name, const char *fmt, ...) : m_logger(l), m_name(name) {
    if (m_logger) {
      va_list ap;
      va_start(ap, fmt);
      m_logger->enter_scope(m_name, fmt, &ap);
      va_end(ap);
    }
  }
};
static int sum(int n, ...) {
  va_list ap, ap2;
  va_start(ap, n);
  va_copy(ap2, ap);
  int s = 0;
  for (int i = 0; i < n; i++) s += va_arg(ap, int);
  for (int i = 0; i < n; i++) s += va_arg(ap2, int);
  va_end(ap2);
  va_end(ap);
  return s;
}
int main() {
  logger lg;
  log_scope sc(&lg, "scope", "%d-%s", 7, "x");
  printf("%s\n", lg.buf);
  lg.log("%s=%d", "k", 42);
  printf("%s %d\n", lg.buf, sum(3, 1, 2, 3));
  return 0;
}
