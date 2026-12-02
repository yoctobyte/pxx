/* typeof(*p) with `void *p` is void (GNU), so `typeof(*p) *` is `void *`.
   Linux container_of_const in virtio vring_interrupt(int, void *_vq).
   bug-c-typeof-of-a-void-pointer-deref-is-refused. Expected output is gcc's. */
#include <stdio.h>
#include <stddef.h>
struct virtqueue { int index; };
struct vring_virtqueue { long pad; struct virtqueue vq; int extra; };
#define container_of(ptr, type, member) ((type *)((char *)(ptr) - offsetof(type, member)))
#define container_of_const(ptr, type, member) \
	_Generic(ptr, \
		const typeof(*(ptr)) *: ((const type *)container_of(ptr, type, member)),\
		default: ((type *)container_of(ptr, type, member)))
#define to_vvq(_vq) container_of_const(_vq, struct vring_virtqueue, vq)
static int get(struct virtqueue *_vq) { struct vring_virtqueue *vq = to_vvq(_vq); return vq->extra; }
static int getc_(const struct virtqueue *_vq) { const struct vring_virtqueue *vq = to_vvq(_vq); return vq->extra; }
static int getv(void *_vq) { struct vring_virtqueue *vq = to_vvq(_vq); return vq->extra + 1; }
int main(void) { struct vring_virtqueue v = { 1, { 2 }, 42 }; printf("%d %d %d\n", get(&v.vq), getc_(&v.vq), getv(&v.vq)); return 0; }
