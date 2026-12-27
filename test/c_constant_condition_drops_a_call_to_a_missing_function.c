/* Linux configures a feature out by making its flag 0 or its predicate a
   `static inline` that returns false, and leaves the feature's functions
   undefined: the dead arms calling them must go, as gcc drops them.
   - `#define S_DAX 0` makes IS_DAX(inode) `inode->i_flags & 0`
     (fs/remap_range.c calls dax_dedupe_file_range_compare under it);
   - `static inline bool arch_vmap_p4d_supported(pgprot_t) { return false; }`
     guards mm/vmalloc.c's call to p4d_free_pud_page.
   pxx kept both calls and vmlinux failed to link. missing_flag and
   missing_pred are defined nowhere, so this links only if both arms go.
   A flag ANDed with a call keeps the call (it has a side effect), and a
   static function that does more than return a constant is still called. */
#include <stdio.h>
#include <stdbool.h>

struct inode { unsigned i_flags; };
#define S_DAX 0
#define IS_DAX(i) ((i)->i_flags & S_DAX)

extern int missing_flag(void);
extern int missing_pred(void);

static inline bool pred_supported(int prot) { return false; }
static inline int pred_count(int prot) { return 3; }

static int calls;
static unsigned next_flags(void) { calls++; return 7; }
static int counted(int p) { calls++; return 0; }

int pick(struct inode *i)
{
    if (!IS_DAX(i))
        return 1;
    return missing_flag();
}

int huge(int prot)
{
    if (!pred_supported(prot))
        return 2;
    return missing_pred();
}

int main(void)
{
    struct inode in = { 0x2000 };
    int r = pick(&in) * 10 + huge(5);
    unsigned keep = next_flags() & S_DAX;
    int c = counted(1);
    printf("%d %d %u %d %d\n", r, pred_count(0), keep, c, calls);
    return 0;
}
