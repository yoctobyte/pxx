/* __attribute__((section)) is scoped as gcc scopes it. After a declarator it
   applies to that declarator only; among the specifiers, to every
   declarator. iw's VENDOR_EVENT puts it on the second declarator of
   `static const struct ev e = {..}, * const e_p __attribute__((section(..)))
   = &e;` and walks __start_..__stop_. pxx stopped scanning at e's
   initialiser brace and the link set never existed. Built with --emit-obj
   and --link: a link set is the linker's. */
#include <stdio.h>
struct ev { int id; };
static const struct ev ev_a = { 7 }, * const ev_a_p __attribute__((used, section("evset"))) = &ev_a;
static const struct ev ev_b = { 9 }, * const ev_b_p __attribute__((used, section("evset"))) = &ev_b;
static const struct ev ev_c = { 100 }, ev_d = { 1000 };
__attribute__((used, section("evset2"))) static const struct ev *const ev_c_p = &ev_c, *const ev_d_p = &ev_d;
extern const struct ev *const __start_evset[];
extern const struct ev *const __stop_evset[];
extern const struct ev *const __start_evset2[];
extern const struct ev *const __stop_evset2[];
static int walk(const struct ev *const *b, const struct ev *const *e, int *sum)
{
    int n = 0;
    for (; b < e; b++) { n++; *sum += (*b)->id; }
    return n;
}
int main(void)
{
    int s1 = 0, s2 = 0;
    int n1 = walk(__start_evset, __stop_evset, &s1);
    int n2 = walk(__start_evset2, __stop_evset2, &s2);
    printf("evset %d entries sum %d\nevset2 %d entries sum %d\n", n1, s1, n2, s2);
    return 0;
}
