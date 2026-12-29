# bug: two test-i386 rows fail at master 2088373c9f

Found 2026-12-29 running the test-i386 rows alone (they are not in gate
quick). Both fail the same with 2088373c9f and with the worktree after it,
so neither is new there; when they started is not measured.

1. i386/fretpa (test/c_function_returning_pointer_to_array.c), against
   gcc -m32:

        static int (*f2(void))[2][4] { return &ga; }
        P((*f2())[1][3]); P(f2()[0][1][3]);

   gcc prints 8 and 8, pxx --target=i386 prints 5 and 5: the second index
   of a pointer to a 2-D array returned by a function reads the wrong row
   (x86-64 is right).

2. i386/test_nilpy_cross32_values: one line differs,

        -3000000000 3000000000 3000000000 3000000001 -3000000000
        +3000000102 3000000102 3000000102 3000000102 -3000000102

   int64 values near 3e9 come out 102 too high (and the 3000000001 case
   loses its +1) on i386.

Wanted: each row passes; then test-i386 can run to its end (both stop the
target's single recipe at the first failure).
