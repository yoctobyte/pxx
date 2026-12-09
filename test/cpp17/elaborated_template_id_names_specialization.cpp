// An elaborated type specifier with a template-id outside a template header
// (gcc's generated gt-ipa-modref.h: struct fast_function_summary<
// modref_summary*,va_gc> * x) declared a new, empty specialization. It
// replaced the instance, and the class lost its constructors (ipa-modref.cc:
// "no constructor of fast_function_summary takes ptr(symbol_table)").
#include <stdio.h>
struct symtab { int k; };
struct va_gc {};
template <class T> struct base { int b; base(symtab *s) : b(s->k) {} };
template <class T, class V> class ffs { private: ffs(); };
template <class T, class V> class ffs<T *, V> : public base<T> { public: ffs(symtab *s); virtual ~ffs() {} int get() { return this->b; } };
template <class T, class V> ffs<T *, V>::ffs(symtab *s) : base<T>(s) {}
struct summ { int x; };
class msums : public ffs<summ *, va_gc> { public: msums(symtab *s) : ffs<summ *, va_gc>(s) {} };
static int peek(void *p) { struct ffs<summ*,va_gc> *x = (struct ffs<summ*,va_gc> *)p; return x->get(); }
int main() { symtab t{5}; msums m(&t); printf("%d %d\n", m.get(), peek(&m)); }
