/* `(*&p)->field`: *&p is p itself, so the arrow takes p's pointed-at record.
   pxx resolved the record of p's own address instead, and every member was
   "no member named". GRUB's list macros expand GRUB_AS_LIST_P(&head) to
   `&(*&head)->next` (about 125 files of GRUB 2.14). */
#include <stdio.h>
struct grub_list { struct grub_list *next; struct grub_list **prev; };
typedef struct grub_list *grub_list_t;
struct term { struct term *next; struct term **prev; const char *name; int v; };
struct term *terms;
#define FIELD_MATCH(ptr, type, field) \
  ((char *) &(ptr)->field == (char *) &((type) (ptr))->field)
#define AS_LIST_P(pptr) \
  (FIELD_MATCH (*pptr, grub_list_t, next) && FIELD_MATCH (*pptr, grub_list_t, prev) ? \
   (grub_list_t *) (void *) pptr : (grub_list_t *) 0)
static void push(grub_list_t *head, grub_list_t item) {
  item->prev = head; item->next = *head;
  if (*head) (*head)->prev = &item->next;
  *head = item;
}
int main(void) {
  static struct term a = { 0, 0, "a", 1 }, b = { 0, 0, "b", 2 };
  struct term **pp = &terms;
  push(AS_LIST_P(&terms), (grub_list_t) &a);
  push(AS_LIST_P(&terms), (grub_list_t) &b);
  printf("%s %d | %s %d\n", (*&terms)->name, (*&terms)->v, (*&terms)->next->name, (**&pp)->next->v);
  printf("%d %d\n", (*&terms)->prev == &terms, (*(&(*pp)))->next->prev == &b.next);
  return 0;
}
