/* Each line names something that does not exist. All compiled, and stored 0
   (or the value in the first member). gcc refuses every one. */
struct s { int a; struct { int p; } q; };
long g1 = (long)&NONE1;
long g2[2] = { (long)&NONE2, 1 };
void (*g3)(void) = NONE3;
struct s v1 = { .none4 = 1 };
struct s v2 = { .q.none5 = 2 };
int main(void) { return 0; }
