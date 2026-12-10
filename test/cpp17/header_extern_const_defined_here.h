// SPDX-License-Identifier: Zlib
// Declared extern here, defined in the main file: external linkage.
extern const char *const names[3];
// Defined here, a const and a constexpr: internal linkage, each object's own.
const int honly = 3;
constexpr int hcx = 4;
