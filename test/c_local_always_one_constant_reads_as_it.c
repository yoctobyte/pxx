/* A local whose every assignment stores the same constant reads as that
   constant, so a branch on it is dead, as gcc drops it: mm/memory.c's
   `bool can_reclaim_pt = reclaim_pt_is_enabled(...)` (a static inline that
   returns false) and later `can_reclaim_pt = false` guard calls to
   functions that do not exist (try_to_free_pte). missing_* are defined
   nowhere: this links only if those arms go. A local that is incremented,
   whose address is taken, that is given two different constants, or that a
   statement assigns from a variable keeps its value. The pure-and fold
   (`p && 0`) is here too: dax_mapping() is `mapping->host && IS_DAX(...)`. */
#include <stdio.h>
#include <stdbool.h>

extern int missing_reclaim(void);
extern int missing_dax(void);

static inline bool reclaim_enabled(unsigned long a, unsigned long b) { return false; }

struct mapping { void *host; unsigned flags; };

static int zap(unsigned long start, unsigned long end, int retry)
{
    bool can_reclaim = reclaim_enabled(start, end);
    bool direct = true;
    int r = 0;
    for (unsigned long a = start; a < end; a++) {
        if (retry)
            can_reclaim = false;
        r++;
    }
    if (can_reclaim && direct && start == end)
        r += missing_reclaim();
    if (can_reclaim)
        r += missing_reclaim();
    return r;
}

static int dax(struct mapping *m)
{
    if (m->host && (m->flags & 0))
        return missing_dax();
    return 5;
}

static void bump(int *p) { (*p)++; }

int main(void)
{
    struct mapping m = { &m, 7 };
    int inc = 0, addr = 0, two = 0, var = 0, v = 9;
    inc++;
    bump(&addr);
    two = 1;
    if (v) two = 2;
    var = 0;
    var = v;
    printf("%d %d %d %d %d %d\n", zap(1, 4, 1), dax(&m), inc, addr, two, var);
    return 0;
}
