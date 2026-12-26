---
summary: "Every unit name that is not found listed every search directory again; compiling a .npy in test/ spent 14 s on it"
type: bug
prio: 40
track: A
---

# A missing unit lists every search directory again

`ResolveCaseInsensitivePath` read the directory for each candidate path, about
1500 listings for one Nil Python program with many imports, 162 of them of
`test/` with 10,000 files. `DirNamesOnce` reads each directory once.
test_nilpy_value_classes_in_the_library: 76 s to 62 s. The rest is compilation
of the library modules it imports.
