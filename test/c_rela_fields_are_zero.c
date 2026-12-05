/* An x86-64 object's RELA fields hold zero, as gas writes them. GRUB's
   grub-mkimage and module loader add the field to S+A-P, so a field that kept
   the baked call displacement sent GRUB's grub_pci_iterate somewhere else.
   Calls between functions (--function-sections relocates them), a forward
   call, a function address taken, and a global read. */
static int counter;
static int later(int x);
static int twice(int x) { return later(x) * 2; }
int (*fp)(int) = twice;
static int later(int x) { counter += x; return x + 1; }
int entry(int x) { return twice(x) + fp(x) + counter; }
