/* The definition c_asm_address_inside_an_extern.c's object links against
   (built by gcc). Bits 528 and 3 are set; 529 and 12 are not. Byte 66 is
   0x01 and byte 1 is 0x00, so a 4-byte read at either would see the same,
   but a read of the wrong object sees neither. */
struct cpuinfo { int a; long b; unsigned cap[24]; };
struct cpuinfo bcd = { 0, 0, { [0] = 8, [16] = 0x10001 } };
