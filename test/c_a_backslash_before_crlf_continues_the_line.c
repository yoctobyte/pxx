/* A file with DOS line endings: a backslash followed by CR LF continues
   the line, as gcc reads CR LF as a newline. jq's vendored
   decNumber/decContext.h continues its #defines that way, and the rest of
   each became stray tokens at top level. This file is CR LF throughout. */
#include <stdio.h>
#define SUM3(a, b, c) ((a) + \
                      (b) + \
                      (c))
#define FLAGS (0x1 |  \
               0x2 |  \
               0x8)
static const char *msg = "spliced \
string";
int main(void)
{
    // a comment continued \
    onto this line
    printf("%d %d %s\n", SUM3(1, 2, 3), FLAGS, msg);
    return 0;
}
