/* vector_size on a declaration that is no typedef is an error
   (bug-c-vector-size-is-silently-ignored) */
int main (void) { int a __attribute__ ((vector_size (16))) = {1}; return sizeof a; }
