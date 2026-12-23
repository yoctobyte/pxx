/* member: needed by main, needs plus_one */
int plus_one(int);
int twice(int x) { return plus_one(2 * x) + 1; }
