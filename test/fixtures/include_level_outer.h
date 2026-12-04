/* test/c_counter_and_include_level.c: level 1 */
#include "include_level_inner.h"
static int outer_level = __INCLUDE_LEVEL__;
