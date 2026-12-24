// pxx --link --freestanding for an aarch64 kernel (Rainyday's kernel.ld):
// .head.text before every .text, whatever the object order; _etext and
// __data_start; --defsym, whose named symbols are GC roots (efi_entry)
        .text
        .globl  later
later:  ret
        .globl  efi_entry
efi_entry:
        ret
        .section .head.text, "ax"
        .globl  _start
_start: b       later
        .quad   _image_size
        .data
        .globl  dword
dword:  .quad   __data_start
