/* The object of test_typed_array_constants_in_an_object.pas: its program runs as a
   constructor, main then calls into it. */
extern int printf(const char *, ...); int kosum(int); int main(void) { for (int i = 0; i < 8; i++) printf("%d\n", kosum(i)); return 0; }
