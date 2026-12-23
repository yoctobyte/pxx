/* pxxrt-anchor.c: compiled with `pxx --emit-obj --shared-runtime`, this
   object is what makes `pxx --link` add crtl's runtime (it references the
   __pxxrt_needed_<arch> marker). ld.sh links it into every program the
   on-site gcc builds, so their libc is crtl. feature-nodisx-gcc-4-7-4-built-by-pxx */
int __pxx_ld_runtime_anchor;

/* C++ exceptions: what crtbegin.o's frame_dummy does in a GNU link, which
   ld.sh drops. pxx --link lays every input's .eh_frame out as the link set
   pxx_eh_frame, zero-terminated; libgcc's unwinder (built without
   .eh_frame_hdr support) finds FDEs only in what __register_frame_info was
   given. Both references are weak: a link with no unwind tables, or without
   libgcc's unwinder (every C program that never throws), leaves them 0 and
   this does nothing. The object is libgcc's `struct object`, six words in
   gcc 4.7; 16 leaves room. */
extern char __start_pxx_eh_frame[] __attribute__((weak));
extern void __register_frame_info(const void *begin, void *ob) __attribute__((weak));
static void *pxx_eh_object[16];

__attribute__((constructor)) static void pxx_register_eh_frame(void)
{
  if (__register_frame_info && __start_pxx_eh_frame)
    __register_frame_info(__start_pxx_eh_frame, pxx_eh_object);
}
