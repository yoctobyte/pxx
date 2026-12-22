/* pxx has no vector types: naming one is an error, not a char
   (bug-c-vector-size-is-silently-ignored) */
typedef char v16qi __attribute__ ((__vector_size__ (16)));
typedef v16qi two;
int main (void) { two a = {1}; return sizeof a; }
