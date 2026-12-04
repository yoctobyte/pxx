/* test/c_counter_and_include_level.c: level 2, the first __COUNTER__ */
#define INNER_LEVEL __INCLUDE_LEVEL__
static int inner_level = __INCLUDE_LEVEL__;
static int inner_counter = __COUNTER__;
