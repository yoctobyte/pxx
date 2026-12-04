/* gcc: redefinition of struct option. pxx kept the first body silently. */
struct option { int a; };
struct option { void *value; };
int main(void) { struct option o; o.value = 0; return 0; }
