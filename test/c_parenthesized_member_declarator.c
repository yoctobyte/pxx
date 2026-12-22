/* A member declarator in redundant parentheses names the member:
   `enum machine_mode (x_regno_save_mode [N][M]);` (gcc 4.7.4 reload.h) and
   `HARD_REG_SET (x[N][M]);` (ira.h). pxx dropped them, so the struct came
   out with a different layout than gcc gives it.
   bug-c-a-parenthesized-member-declarator-was-dropped */
#include <stdio.h>
#include <stddef.h>
enum mm { VOIDm, SIm, DIm };
typedef unsigned long hrs[2];
struct tr {
    int a;
    enum mm (x_mode [3][2]);
    hrs (x_set[4]);
    int (b);
    int *(pp);
    int c;
};
struct tr g;
int main(void)
{
    g.x_mode[2][1] = DIm; g.x_set[3][1] = 7; g.b = 5; g.c = 9;
    printf("%d %d %d %d %d %d %d %d\n", (int)sizeof(struct tr), (int)offsetof(struct tr, x_mode), (int)offsetof(struct tr, x_set),
           (int)offsetof(struct tr, b), (int)offsetof(struct tr, pp), (int)offsetof(struct tr, c), g.x_mode[2][1], (int)g.x_set[3][1] + g.b + g.c);
    return 0;
}
