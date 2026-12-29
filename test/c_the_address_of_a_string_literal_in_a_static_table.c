/* `&"text"` is the address of the string literal's array, the same address
   as the literal itself. As a constant in a static table of integers (Linux's
   8250_pci.c REPORT_CONFIG: `(kernel_ulong_t)&"PARPORT_SERIAL"`), it is
   placed in .data with a relocation. */
#include <stdio.h>

struct id_row { unsigned short vendor; unsigned short device; unsigned long note; };

static const struct id_row table[] = {
	{ 0x10, 0x20, 0 },
	{ 0x11, 0x21, (unsigned long)&"held by the parallel driver" },
	{ 0x12, 0x22, (unsigned long)&"OPTION_" "MISSING" },
};

int main(void)
{
	int i;
	for (i = 0; i < 3; i++)
		printf("%x:%x %s\n", table[i].vendor, table[i].device,
		       table[i].note ? (const char *)table[i].note : "-");
	return 0;
}
