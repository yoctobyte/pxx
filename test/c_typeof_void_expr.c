/* SPDX-License-Identifier: Zlib */
/* typeof of a VOID expression is void: `*p` of a `void *` (GNU C). systemd's const_generic() casts a bsearch result
   to `const typeof(*bsearch(...)) *`, i.e. `const void *`; pxx refused it as
   "typeof of an untyped expression". Row c_tyvoid26, against gcc.
   feature-c-typeof */
#include <stdio.h>
#include <stdlib.h>

static int cmpi(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }

#define K(p) _Generic((p), const void *: "const void *", void *: "void *", default: "OTHER")

int main(void)
{
    int a[5] = { 1, 3, 5, 7, 9 }, key = 7;
    void *vp = a;
    const void *cvp = a;
    typeof(*vp) *p1 = vp;                               /* void * */
    const typeof(*vp) *p2 = vp;                         /* const void * */
    const typeof(*bsearch(&key, a, 5, sizeof a[0], cmpi)) *hit =
        (const typeof(*bsearch(&key, a, 5, sizeof a[0], cmpi)) *) bsearch(&key, a, 5, sizeof a[0], cmpi);
    typeof(*vp) *p3 = cvp == 0 ? 0 : (void *) a;        /* void * */

    printf("%s %s %s %s\n", K(p1), K(p2), K(hit), K(p3));
    printf("%d %d %d\n", *(const int *) hit, (int)((const int *) hit - a), (int)sizeof(*p1));
    printf("%d\n", *(int *) p3 + *(int *) p1);
    return 0;
}
