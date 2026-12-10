---
title: "--dump-pp: print the preprocessed source before any C++ lowering"
status: done
owner: claude-dupwt
area: tooling
---

# --dump-pp

For C++, `--dump-cpp` prints the lowered C, not the preprocessed C++, so
there was no way to get one self-contained file for test-case reduction
(cvise) that pxx compiles exactly as it compiled the original. g++ -E does
not do it either: g++'s `__has_builtin` answers differently, so libstdc++
takes paths pxx lacks (`__type_pack_element`).

`--dump-pp` writes the source right after pxx's preprocessor and exits.

To recompile such a dump:

    PXX_HOME=~/pxx-dupwt pxx --cxx17 -c -nostdinc \
      -DPXX_CRTL_STDARG_H -DPXX_CRTL_COMPLEX_TYPES_H dump.cc dump.o

- The two guards stop pxx injecting stdarg.h and pxx/complex_types.h a
  second time.
- Drop any warning lines at the top.
- Keep the `# N "file"` markers: pxx treats header code differently.
- Rename the marker before the main file's own code to the dump's name,
  otherwise its functions are not roots.
