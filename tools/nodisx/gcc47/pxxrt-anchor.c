/* pxxrt-anchor.c: compiled with `pxx --emit-obj --shared-runtime`, this
   object is what makes `pxx --link` add crtl's runtime (it references the
   __pxxrt_needed_<arch> marker). ld.sh links it into every program the
   on-site gcc builds, so their libc is crtl. feature-nodisx-gcc-4-7-4-built-by-pxx */
int __pxx_ld_runtime_anchor;
