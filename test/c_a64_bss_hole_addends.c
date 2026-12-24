extern unsigned long ext_tbl[512];
static unsigned char tables[2][4096] __attribute__((aligned(4096)));
static int used;
unsigned long take(void) { return (unsigned long)tables[used++] + ext_tbl[used]; }
int count(void) { return used; }
