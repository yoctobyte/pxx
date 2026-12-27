/* Linux's mm/slub.o got a .fini_array calling __kmalloc_node_noprof at
   exit. Two faults met there:
   - `size_t (size)`, a parenthesised parameter name (DECL_BUCKET_PARAMS),
     ended a function typedef's parameter list at its `)`, so the
     prototype EXPORT_SYMBOL's `extern typeof(f) f;` expands to left a
     `(` open, and the attribute scan of the declaration ran on into the
     functions after it;
   - there it read "destructor" inside cleanup(class_preempt_destructor),
     guard(preempt)'s cleanup function, as __attribute__((destructor)).
   The real destructor still runs at exit: the row expects
   "alloc 7 body cleanup 1 at-exit", and, for an object, bye as the only
   routine the fini thunk calls. */
#include <stdio.h>

static int cleaned;

typedef struct { void *lock; } class_preempt_t;
static inline void class_preempt_destructor(class_preempt_t *_T)
{
    (void)_T; cleaned = 1;
}
static inline class_preempt_t class_preempt_constructor(void)
{
    class_preempt_t _t = { .lock = (void *)1 };
    return _t;
}
#define CLASS(_name, var) \
    class_##_name##_t var __attribute__((cleanup(class_##_name##_destructor))) = \
        class_##_name##_constructor
#define guard(_name) CLASS(_name, guard_var)

void *alloc_node(size_t (size), int flags, int node);
void *alloc_node(size_t (size), int flags, int node)
{
    printf("alloc ");
    return (void *)(size + flags + node);
}
extern typeof(alloc_node) alloc_node;

static void defer_free(int x)
{
    guard(preempt)();
    printf("%d body ", x);
}

static void __attribute__((destructor)) bye(void) { printf("at-exit\n"); }

int main(void)
{
    defer_free((int)(long)alloc_node(4, 2, 1));
    printf("cleanup %d ", cleaned);
    return 0;
}
