/* `ljmpl *%0` / `lcalll *%0` / `ljmpw *%0`: a far jump or call through a
   memory operand (FF /5, FF /3; 66 for w). Linux's machine_real_restart
   (arch/x86/kernel/reboot.c). Never run: the row checks the encoding. */
struct hdr { unsigned int restart; } *h;
unsigned int farp[2];
void f(unsigned type) { asm volatile("ljmpl *%0" : : "m"(h->restart), "D"(type)); }
void g(void)
{
    asm volatile("lcalll *%0" : : "m"(farp[0]));
    asm volatile("ljmpw *%0" : : "m"(farp[0]));
    asm volatile("ljmp *%0" : : "m"(farp[0]));
}
int main(void) { return 0; }
