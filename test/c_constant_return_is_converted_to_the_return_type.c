/* A call to a static function whose whole body returns a constant folds to
   that constant (ProcConstRetSet), and the constant is the value the CALLER
   sees: converted to the return type. `unsigned char f(void) { return 300; }`
   gives 44, signed char 200 gives -56, short 70000 gives 4464, _Bool 5
   gives 1. The fold gave 300, 200 and 70000. */
#include <stdio.h>
#include <stdbool.h>

static unsigned char f1(void) { return 300; }
static signed char f2(int x) { return 200; }
static short f3(void) { return 70000; }
static bool f4(void) { return 5; }
static unsigned short f5(void) { return -1; }
static unsigned f6(void) { return -2; }

int main(void)
{
    printf("%d %d %d %d %d %u\n", f1(), f2(3), f3(), f4(), f5(), f6());
    return 0;
}
