/* tools/nodisx/ld -T test: PHDRS, AT, ADDR, fill, KEEP, QUAD, DISCARD, PROVIDE, ASSERT, SIZEOF_HEADERS. */
OUTPUT_FORMAT("elf64-x86-64")
ENTRY(_start)
absval = 7;
PHDRS { text PT_LOAD FLAGS(5); data PT_LOAD FLAGS(6); }
SECTIONS
{
  . = 0x400000 + SIZEOF_HEADERS;
  .text : AT(ADDR(.text)) { *(.text .text.*) } :text = 0xcccccccc
  _etext = .;
  .rodata : { *(.rodata .rodata.*) . = ALIGN(8); marker = .; QUAD(0x1122334455667788) }
  . = ALIGN(0x1000);
  tab : { __start_tab = .; KEEP(*(tab)) __stop_tab = .; } :data
  .data : { *(.data) }
  .bss : { *(.bss) *(COMMON) }
  /DISCARD/ : { *(.comment) *(.note.*) *(.eh_frame) }
  PROVIDE(provided = marker);
  PROVIDE(unused_provide = 1);
  ASSERT(SIZEOF(.text) > 0, "no text")
}
