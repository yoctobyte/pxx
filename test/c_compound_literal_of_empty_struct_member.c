/* A static struct whose member is a compound literal of a struct that
   holds an EMPTY struct (Linux UP arch_spinlock_t in DEFINE_MUTEX:
   .wait_lock = (raw_spinlock_t) { .raw_lock = { }, }), with -ffreestanding,
   where every initialiser is baked. Compared with gcc.
   goal-compile-linux-tinyconfig */
#include <stdio.h>
typedef struct { } arch_spinlock_t;
typedef struct raw_spinlock { arch_spinlock_t raw_lock; } raw_spinlock_t;
typedef struct { long counter; } atomic64_t;
struct list_head { struct list_head *next, *prev; };
struct mutex { atomic64_t owner; raw_spinlock_t wait_lock; struct list_head wait_list; };
static struct mutex once_mutex = { .owner = { (0) } , .wait_lock = (raw_spinlock_t) { .raw_lock = { }, } , .wait_list = { &(once_mutex.wait_list), &(once_mutex.wait_list) } };
static raw_spinlock_t l2 = (raw_spinlock_t) { .raw_lock = { } };
int main(void)
{
    printf("%d %d %d\n", (int)sizeof(struct mutex), once_mutex.wait_list.next == &once_mutex.wait_list, (int)sizeof(l2));
    return 0;
}
