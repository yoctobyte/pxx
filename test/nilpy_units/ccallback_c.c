/* C functions a Nil Python program imports: callbacks and buffers */
typedef unsigned char u8;
typedef int (*report_fn)(int id, long buf, int len);
typedef void (*note_fn)(int id);
typedef double (*mix_fn)(double a, double b);
static report_fn on_report;
static note_fn on_note;
void set_report(report_fn f) { on_report = f; }
void set_note(note_fn f) { on_note = f; }
int have_report(void) { return on_report != 0; }
int peek8(long p, int i) { return ((u8 *)p)[i]; }
void poke8(long p, int i, int v) { ((u8 *)p)[i] = (u8)v; }
int sum8(const u8 *p, int n) { int i, s = 0; for (i = 0; i < n; i++) s += p[i]; return s; }
void fill8(u8 *p, int n, int v) { int i; for (i = 0; i < n; i++) p[i] = (u8)(v + i); }
int text_len(const char *s) { int n = 0; while (s[n]) n++; return n; }
double mix(double f(double, double), double a, double b) { return f(a, b) + 0.5; }
int run(int id)
{
  u8 b[8] = {5, 6, 0};
  int n = on_report ? on_report(id, (long)b, 8) : -1;
  if (on_note) on_note(id);
  return n * 10000 + b[0] * 100 + b[1];
}
