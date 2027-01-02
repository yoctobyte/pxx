---
summary: "An object with more than 65279 sections had its section numbers cut to 16 bits: symbols became undefined or named another section"
type: bug
prio: 60
track: C
status: done
---

# A static function stays an undefined global (more than 65535 sections)

Found by the pxx session in llvm's OpenMPDecompositionTest.cpp. Not the C front
end: with --function-sections that object has 99274 sections, and the x86-64
and aarch64 writer stored e_shnum and st_shndx in 16 bits. Section 65536 read
as 0, so its one function was undefined. Every later symbol named a section
65536 too low, and 246 had a reserved number. So not always loud.

Fixed:
- writeELFRelX64General uses ELF's extended numbering from 65280 sections on:
  the count in section header 0, SHN_XINDEX in the symbol, .symtab_shndx.
- pxx --link and --rename-globals read it. Special sections are negative
  numbers inside the reader, as $FFF1 and $FFF2 can be real sections now.
- The 32-bit writers and the assembler's stop with an error instead. That
  error has not been seen in a test.

Two quadratic steps on the way, both with the same object as before:
- a table of addresses in C data was baked twice, and the second time moved
  the whole relocation list per entry (34000 functions: 83 s, now 18). The
  order of relocations can differ when an initialiser overwrites an entry.
- each data relocation walked all symbols (48000 variables: 210 s, now 9).
  The i386 writer uses the same index; what
  is left there: perf-a-i386-walks-every-symbol-per-global-reference.

Test: test/c_object_with_more_than_65535_sections.c, linked by pxx and by ld.
