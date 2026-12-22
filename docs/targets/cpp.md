---
title: C++ Frontend
order: 65
---

# C++ Frontend (`.cpp`), experimental

PXX compiles C++17. The frontend is new (December 2026) and experimental, but
it is past toy programs: it compiles gcc 15.2, and the resulting compiler
generates the same code as one built by g++.

It parses C++ into a typed tree, resolves names, overloads and templates, and
emits C, which the [C frontend](./c-frontend.md) compiles. Names and class
layouts follow the Itanium C++ ABI, as g++'s do, so PXX and g++ object files
link together.

## What it compiles

| Program | Result |
| --- | --- |
| **gcc 15.2** | From the release source, unpatched. PXX compiles the 674 files of the compiler proper, the C++ front end, and gcc's own support libraries, and the resulting `cc1plus` works. It compiled 448 C++ test programs at each of six `-O` levels to assembly identical to that of a g++-built `cc1plus` (14 December 2026). It also compiles gcc's own sources: four checked files, 436,000 lines of assembly, came out identical (22 December 2026). |
| **CMake** | All 478 C++ files compile. Configuring CMake's own source tree gives the same `build.ninja` as a g++-built CMake. |
| **Ninja** | Builds, and passes its 394 tests. |
| **LevelDB** | Builds, and passes its 211 tests (2 skipped: they need a compression library). |
| **LLVM** | Two libraries so far, not clang: 153 of the 155 C++ files of `Support` compile, and the `ADT` unit tests pass, 1,747 of 1,747. |
| **nlohmann/json** | 174 of the 176 unit-test files compile. |

All measured on x86-64, between 13 and 22 December 2026.

What the gcc result does not cover: GMP, MPFR and MPC were built with gcc, the
final link used g++ and the system's libstdc++, and gcc's generated source
files came from a normal gcc build tree. A full bootstrap on a machine without
any gcc, with PXX building libstdc++ too, is the goal and has not been done.

## Using it

C++17 needs a flag, `--cxx17`. Without it a `.cpp` file goes to an older,
much smaller frontend that knows only basic classes and templates.

Use a compiler built from current source. The pinned v456 has the flag, but it
predates most of the C++ work and cannot compile the standard headers:

```bash
cp stable_linux_amd64/default/pinned compiler/pascal26
make compiler/pascal26
```

A program that includes no standard header needs nothing else:

```bash
compiler/pascal26 --cxx17 shapes.cpp shapes
```

For the standard library, PXX uses the system's: the headers of libstdc++ 15,
and `libstdc++.so.6` at run time. The include paths are not found
automatically yet, so they go on the command line. On Debian or Ubuntu with
g++ 15 installed, from the PXX checkout:

```bash
CXX17="--cxx17 -nostdinc
  -D__cplusplus=201703L -D__GNUG__=15 -D__x86_64__=1 -D__linux__=1
  -I/usr/include/c++/15 -I/usr/include/x86_64-linux-gnu/c++/15
  -I/usr/lib/gcc/x86_64-linux-gnu/15/include
  -I/usr/include/x86_64-linux-gnu -I/usr/include
  -include tools/cxx/gxx15-cxx17-predefs.h"

compiler/pascal26 $CXX17 words.cpp words
```

This program compiles that way and prints the same as its g++ build:

```cpp
#include <algorithm>
#include <iostream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

int main() {
    std::istringstream in("the cat and the dog and the bird");
    std::map<std::string, int> count;
    for (std::string w; in >> w;) ++count[w];

    std::vector<std::pair<std::string, int>> v(count.begin(), count.end());
    std::stable_sort(v.begin(), v.end(),
                     [](const auto &a, const auto &b) { return a.second > b.second; });
    for (const auto &[word, n] : v) std::cout << word << ' ' << n << '\n';

    try {
        count.at("fish");
    } catch (const std::out_of_range &) {
        std::cout << "no fish\n";
    }
}
```

With `-c`, PXX writes an object file. Link it with g++, on its own or with
objects g++ made. Pass `-no-pie`:

```bash
compiler/pascal26 $CXX17 -c greet.cpp greet.o
g++ -no-pie main.o greet.o -o hello
```

## Limitations

- **x86-64 only.** `--cxx17` fails to build a program for the other targets,
  because the exception runtime needs libstdc++.
- **Not dependency-free.** Unlike PXX's other output, a C++ program links
  libstdc++, libgcc_s and glibc dynamically, even if it includes no standard
  header.
- **`static_assert` is not checked.** It is parsed and ignored, so a false one
  compiles.
- **C++17, not later.** No concepts, coroutines or modules.
- **Exceptions thrown inside `libstdc++.so`** reach your `catch`, but skip the
  destructors of the library's own frames on the way.
- **Slow on big files.** The program above takes about 7 seconds. The largest
  json test files took minutes and up to 4 GB of memory.
- Valid code can still be refused. A refusal is an error message; wrong output
  is a bug, so please [report it](../reference/reporting-bugs.md). Known ones are the `cxx17` tickets on the
  project board.

## Next

- [C Frontend](./c-frontend.md)
- [Other frontends](./other-frontends.md)
- [Command-line reference](../reference/cli.md)
