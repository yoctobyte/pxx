/* File-scope asm data with a constant EXPRESSION, `.long (~0), 0` (Linux's
   PCI_ANY_ID in a DECLARE_PCI_FIXUP .pci_fixup_header entry, with the
   hook as `.long hook - .`). --emit-obj; the row reads the bytes. */
void hook(void *dev) { (void)dev; }
asm(".section .pci_fixup_header, \"a\"\n"
    ".balign 16\n"
    ".short 0x8086, 0x2670\n"
    ".long (~0), (1 << 4) | 1\n"
    ".long hook - .\n"
    ".previous\n");
int main(void) { return 0; }
