# bug: an ESP object's .data keeps the padding before a const object

c_esp_obj_data_layout red on master (esp32s3, esp32c3; reported by
frank-user 2026-12-30): `counter` at .data+0x10 instead of 0, a 16-byte hole
of RAM at the start of .data. Also in pin v457.

Bisected on seven (git bisect, FPC builds, from 4d9bdb88b0 where the row was
made green): 047fff63a8 "C: pull the _Complex layouts at file scope". Since
then every C file starts with the three __pxx_complex_* structs; the layout
of Data[] in front of the user's objects shifted, and the `static const char
greeting[]` that moves to .rodata now sits 8-aligned right after another
read-only range, with 8 zero bytes of alignment padding in between.

That padding became an RW piece of its own (RoLayoutPrepare: every gap
between read-only ranges is RW). It has no symbol, so RwPieceModulus keeps
the default 16-byte residue, and the next RW piece (`counter`) followed it at
16. ConstObjPaddedEnd already took the padding AFTER such an object; nothing
took the padding before it.

## Fixed (2026-12-30)

elfwriter.inc ConstObjPaddedStart: a C const object moved to .rodata
(ObjRoAdoptDeadTypedConsts) also takes the zero bytes before it, when they
start exactly where another read-only range ends, are fewer than 16, hold no
data symbol and nothing references them (code, data pointers, self-relative
words). The padding lands in .rodata (flash) instead of .data (RAM).

Test: the existing c_esp_obj_data_layout rows (esp32s3 and esp32c3) pass
again: counter at 0, .data 0x10.
