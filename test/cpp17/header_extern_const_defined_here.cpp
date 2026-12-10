// SPDX-License-Identifier: Zlib
// A namespace-scope const the header declares `extern` and this file defines
// (rtl.h's rtx_name, hash-table.h's prime_tab) has external linkage
// ([basic.link]/3). The rule giving header-defined consts internal linkage
// looked at the first declaration's file, the header, and made these
// `static`: 21 gcc generators and cc1 failed to link. The Makefile row checks
// the object's global symbols: names and x global, honly and hcx not.
#include "header_extern_const_defined_here.h"
extern const int x;
const int x = 1;
const char *const names[3] = { "a", "b", "c" };
int use (void) { return honly + hcx + x + names[0][0]; }
