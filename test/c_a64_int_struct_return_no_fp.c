/* a 16-byte integer struct comes back in x0/x1: the caller must not park
   and reload d0..d3 around it (an ldp d zeroes the top of v0..v3, which a
   kernel's integer-only code must leave alone; Rainyday's /proc reads) */
typedef struct { long a, b; } pair;
pair get(int);
long use(int n) { pair p = get(n); return p.a + p.b; }
