#!/bin/sh
# crtl-cxx-fix.sh DIR: adjust a COPY of crtl's headers (DIR, the new gcc's
# native system header directory) for a foreign C++ compiler, g++ 4.7.4, the
# way gcc's own fixincludes adjusts a libc's. crtl itself is written for
# pxx, whose C++ front end reads it as it is, and pxx defines no macro of its
# own that crtl could test, so the changes live here, in the copy:
#   - every header is extern "C" under __cplusplus (crtl has no
#     __BEGIN_DECLS; g++ otherwise gives its functions C++ linkage, and
#     libstdc++'s own declarations then conflict: math_stubs_float.cc)
#   - time.h declares time() as a function, asm-named __crtl_time, instead
#     of crtl's function-like macro (libstdc++'s <ctime> says `using ::time`)
#   - math.h's long double names (powl(x, y) -> pow(x, y), ...) are not
#     macros in C++: libstdc++ declares and stubs them itself
#   - sys/_types.h loses `typedef ... __size_t`: gcc's <stddef.h> uses that
#     name as an empty guard macro, and the typedef then declares nothing
#     (an error in C++); crtl does not use the name
# Idempotent (a marker line). Ticket: feature-nodisx-gcc-4-7-4-built-by-pxx.
set -eu
D=${1:?usage: crtl-cxx-fix.sh DIR}
[ -f "$D/.cxx-fixed" ] && exit 0
find "$D" -name '*.h' -type f | while read -r h; do
  {
    printf '#ifdef __cplusplus\nextern "C" {\n#endif\n'
    cat "$h"
    printf '\n#ifdef __cplusplus\n}\n#endif\n'
  } > "$h.fix"
  mv "$h.fix" "$h"
done
sed -i 's/^typedef unsigned long __size_t;$/\/* __size_t: a guard macro of gcc'"'"'s <stddef.h> (crtl-cxx-fix.sh) *\//' "$D/sys/_types.h"
sed -i 's/^#define time(t) __crtl_time(t)$/#ifdef __cplusplus\nextern time_t time(time_t *t) __asm__("__crtl_time");\n#else\n#define time(t) __crtl_time(t)\n#endif/' "$D/time.h"
# math.h's long double names are macros over the double functions
# (`#define powl(x, y) ((long double)pow(x, y))`); in C++ libstdc++ declares them itself
# and defines its own stubs (math_stubs_long_double.cc), which the macros
# would turn into redeclarations of pow & co
sed -i -E 's/^(#define [a-z0-9]+l\(.*\) (\(\(long double\))?[a-z0-9]+\(.*\))$/#ifndef __cplusplus\n\1\n#endif/' "$D/math.h"
: > "$D/.cxx-fixed"
