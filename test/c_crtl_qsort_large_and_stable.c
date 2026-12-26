/* qsort and qsort_r on 300000 elements: sorted, stable (equal keys keep
   their order, as glibc's merge sort keeps them), and fast (crtl's was an
   insertion sort: Linux's modpost ran for over ten minutes).
   feature-nodisx-linux-recipe */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>

struct rec { int key; int seq; };

static int by_key(const void *a, const void *b) {
  const struct rec *x = a, *y = b;
  return (x->key > y->key) - (x->key < y->key);
}

static int by_key_r(const void *a, const void *b, void *arg) {
  const struct rec *x = a, *y = b;
  int dir = *(int *)arg;
  return dir * ((x->key > y->key) - (x->key < y->key));
}

static int cmp_int(const void *a, const void *b) {
  int x = *(const int *)a, y = *(const int *)b;
  return (x > y) - (x < y);
}

#define N 300000

int main(void) {
  static struct rec r[N];
  static int v[N];
  unsigned s = 12345;
  unsigned long long h = 0;
  int i, bad = 0, dir = -1;
  for (i = 0; i < N; i++) {
    s = s * 1103515245u + 12345u;
    r[i].key = (int)((s >> 16) % 1000);   /* many ties */
    r[i].seq = i;
    v[i] = (int)(s >> 1) - (1 << 30);
  }
  qsort(r, N, sizeof r[0], by_key);
  for (i = 1; i < N; i++)
    if (r[i - 1].key > r[i].key || (r[i - 1].key == r[i].key && r[i - 1].seq > r[i].seq)) bad++;
  for (i = 0; i < N; i++) h = h * 31 + (unsigned)r[i].seq;
  printf("qsort: %d out of order, hash %llu\n", bad, h);

  qsort_r(r, N, sizeof r[0], by_key_r, &dir);
  bad = 0;
  for (i = 1; i < N; i++)
    if (r[i - 1].key < r[i].key) bad++;
  h = 0;
  for (i = 0; i < N; i++) h = h * 31 + (unsigned)r[i].seq;
  printf("qsort_r descending: %d out of order, hash %llu\n", bad, h);

  qsort(v, N, sizeof v[0], cmp_int);
  bad = 0;
  for (i = 1; i < N; i++) if (v[i - 1] > v[i]) bad++;
  printf("ints: %d out of order, first %d last %d\n", bad, v[0], v[N - 1]);

  qsort(v, 1, sizeof v[0], cmp_int);
  qsort(v, 0, sizeof v[0], cmp_int);
  printf("done\n");
  return 0;
}
