---
title: "tools/elf_reader_vs_readelf.sh is red on master: ld says .rodata overlaps .init_array"
status: done
area: elf / tests
created: 2026-12-23
---

On master 9590b11c45 (seven, 2026-12-23) the row fails before it compares
anything:

    ld.bfd: section .rodata LMA [0x464000,0x464966] overlaps section .init_array LMA [0x464000,0x46400f]
    ld.bfd: section .fini_array LMA [0x464010,0x464027] overlaps section .rodata LMA [0x464000,0x464966]
    FAIL elf-reader: ld could not link the subject at the layout's addresses

The script relinks its subject with ld at the addresses of pxx's own layout;
.init_array/.fini_array now sit at the start of the page .rodata also starts at.
Either the layout the script reads back no longer names those two sections
(they arrived later than the script), or the layout really overlaps them. Not
chased: found while checking the direct-call change, which does not cause it
(same failure without it).

## Fixed (2026-12-23)

The layout really has a .rodata now (crtl's string literals, one section
each), and the c/d/x relink pinned every output section but that one, so ld
put it at its default address, on the pinned .init_array. The relink now
pins .rodata too when the layout prints one, as the GC row already did.
seven: ELF-READER-ORACLE-COMPLETE.
