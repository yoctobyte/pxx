/* The port string instructions insb/insw/insl and outsb/outsw/outsl, with
   and without rep (Linux lib/iomap.c, ioread8_rep). They need I/O
   privilege, so the row checks the encoding, not a run. */
void port_in(void *p, unsigned long n, unsigned short port)
{
    asm volatile("rep insb" : "+D"(p), "+c"(n) : "d"(port) : "memory");
    asm volatile("rep insw" : "+D"(p), "+c"(n) : "d"(port) : "memory");
    asm volatile("rep insl" : "+D"(p), "+c"(n) : "d"(port) : "memory");
    asm volatile("insb" : "+D"(p) : "d"(port) : "memory");
}
void port_out(const void *p, unsigned long n, unsigned short port)
{
    asm volatile("rep outsb" : "+S"(p), "+c"(n) : "d"(port));
    asm volatile("rep outsw" : "+S"(p), "+c"(n) : "d"(port));
    asm volatile("rep outsl" : "+S"(p), "+c"(n) : "d"(port));
    asm volatile("outsl" : "+S"(p) : "d"(port));
}
/* a segment prefix as its own word (Linux's clean_cache_range pads clflush
   with ds to clflushopt's length) */
void flush(volatile char *p)
{
    asm volatile("ds clflush %0" : "+m"(*p));
    asm volatile("ds; clflush %0" : "+m"(*p));
}
int main(void) { return 0; }
