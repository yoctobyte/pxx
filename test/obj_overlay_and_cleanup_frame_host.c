#include <stdio.h>
int obj_len(int); int obj_overlap(void);
int main(void) { printf("%d %d %d\n", obj_len(5), obj_len(1), obj_overlap()); return 0; }
