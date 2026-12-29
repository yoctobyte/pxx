/* `#x` escapes a backslash only inside a string or character literal of
   the argument (C 6.10.3.2); outside one it stays a single backslash.
   Linux passes gas macro arguments through C macros and __stringify:
   __FILL_RETURN_BUFFER(\reg,\nr) must reach gas as `\nr`, and pxx wrote
   `\\nr`, which gas read as `\` and the argument (`\32/2`). Both forms
   are checked: one parameter, and a variadic one (`#__VA_ARGS__`, also
   GNU `x...`), which also kept no white space inside a literal. The
   test reads the preprocessed text (pxx --dump-pp): compiled, the strings'
   \r and \n would be escapes. The .expected lines are gcc -E's.
   bug-c-stringize-escapes-a-backslash-outside-a-literal */
#include <stdio.h>

#define ONE(x) #x
#define VA(...) #__VA_ARGS__
#define GNU(x...) #x
#define FILL(reg, nr) mov $(nr/2), reg

#define XONE(x) ONE(x)
#define XGNU(x...) GNU(x)

int main(void)
{
    puts(ONE(\reg));
    puts(XONE(\nr \\ end));
    puts(XGNU(FILL(\reg,\nr)));
    puts(VA(\a, "q\\ \"  two  spaces", '\'', '\\' \t));
    puts(GNU(x   y   "a   b"   \z));
    puts(ONE("in \\ lit"  \out  '"'));
    return 0;
}
