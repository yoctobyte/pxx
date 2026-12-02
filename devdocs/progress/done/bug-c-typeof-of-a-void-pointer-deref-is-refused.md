---
title: "C: typeof(*p) with a void pointer p was refused"
status: done
owner: claude-dupwt
prio: 80
area: cfront
---

Linux's container_of_const is
`_Generic(ptr, const typeof(*(ptr)) *: (const type *)..., default: (type *)...)`.
virtio's `vring_interrupt(int irq, void *_vq)` passes a void pointer, so the
operand is `typeof(*(void *))`, which gcc reads as `void` (a GNU extension).
pxx refused it: "C: typeof of an untyped expression is not supported". That
kept virtio_ring.c, the last gcc object in virtio.a, out of a pxx-built
drmhost-virtio.

Fix (cparser.inc, the typeof(expr) arm of ParseCDeclType): a deref whose
type pxx has no kind for is void, so `typeof(*p) *` is `void *`. Any other
untyped expression is still refused.

With it all 19 virtio.a objects are pxx's. Test row c_tyvoid26 (gcc's output):
container_of_const on a plain, a const and a void pointer.
