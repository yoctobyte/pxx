/* Sections for test/nodisx_ld/orphan.lds: two .data.<name> orphans and a
   code orphan beside the sections the script names. */
int plain_data = 1;
int orphan_one __attribute__((section(".data.orphan_one"))) = 2;
int orphan_two __attribute__((section(".data.orphan_two"))) = 3;
int init_value __attribute__((section(".init.data"))) = 4;
int zeroed;
__attribute__((section(".text.orphan_code"))) int orphan_code(void) { return 5; }
int entry(void) { return plain_data + orphan_one + orphan_two + init_value + zeroed + orphan_code(); }
