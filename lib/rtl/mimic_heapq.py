# SPDX-License-Identifier: 0BSD
"""mimic_heapq -- CPython's `heapq` module: a list used as a binary min-heap.

Reached as `import heapq`, which the NilPy import resolver maps to this file and
announces (`note: heapq -> mimic_heapq (shim)`). Not named `heapq.py`: no file
in this tree carries an upstream package name, so the tree always says what a
thing is, and `--no-shims` can refuse the whole category by the `mimic_`
mapping rather than by a list of names. Same reasoning as [[mimic_bisect]],
which is this shim's closest sibling -- both are algorithms over a plain list.

WHY THIS ONE IS SAFE TO WRITE COMPLETE, and it is the bisect argument exactly:
`heapq` is an algorithm, not a platform surface. It touches nothing but the list
handed to it, it is fully specified by CPython's docs, and there is no backend
to be wrong about and no version drift to track. So "complete" is achievable
here and verifiable by comparing VALUES against CPython, which
test/test_nilpy_mimic_heapq.npy does.

THE HEAP LAYOUT IS PART OF THE OBSERVABLE BEHAVIOUR, NOT AN IMPLEMENTATION
DETAIL, WHICH IS WHY THE SIFT ALGORITHMS HERE MATCH CPYTHON'S RATHER THAN BEING
MERELY CORRECT. `heapq` does not promise an order for equal elements, but it
does hand you the list, and real code prints it, compares it, and persists it.
Any correct min-heap satisfies `heap[0] == min(heap)`; only CPython's own
sift-up/sift-down pair reproduces its exact array. A textbook heapify that
happens to satisfy the invariant would make every whole-list assertion in a
differential test fail for no defect -- and then the test gets weakened to
popping elements one at a time, which is the assertion that cannot see a layout
bug at all. So: same algorithms, and the test compares the whole list.

`_siftdown` and `_siftup` keep their CPython names and their leading underscore
deliberately. They are private, but they are private names that real code
reaches for (CPython's own `Lib/queue.py` does not, but third-party heap code
does), and a shim whose private helpers are spelled differently fails in a way
that reads as a missing feature rather than as a deliberate subset.
"""
from typing import Any



def _siftdown(heap, startpos, pos):
    """Move heap[pos] UP toward startpos until its parent is no larger."""
    newitem = heap[pos]
    while pos > startpos:
        parentpos = (pos - 1) >> 1
        parent = heap[parentpos]
        if newitem < parent:
            heap[pos] = parent
            pos = parentpos
        else:
            break
    heap[pos] = newitem


def _siftup(heap, pos):
    """Move heap[pos] DOWN to a leaf, then sift the moved item back up.

    The trailing _siftdown is not redundant and is where a hand-rolled heapify
    diverges from CPython: this descends to a LEAF unconditionally, choosing the
    smaller child, and only then restores the invariant upward. Comparing the
    item against both children on the way down instead is also a valid heap and
    produces a different array.
    """
    endpos = len(heap)
    startpos = pos
    newitem = heap[pos]
    childpos = 2 * pos + 1
    while childpos < endpos:
        rightpos = childpos + 1
        if rightpos < endpos and not heap[childpos] < heap[rightpos]:
            childpos = rightpos
        heap[pos] = heap[childpos]
        pos = childpos
        childpos = 2 * pos + 1
    heap[pos] = newitem
    _siftdown(heap, startpos, pos)


def heappush(heap, item):
    """Push item onto heap, keeping the heap invariant."""
    heap.append(item)
    _siftdown(heap, 0, len(heap) - 1)


def heappop(heap):
    """Pop and return the smallest item; the heap stays a heap."""
    lastelt = heap.pop()
    if len(heap) > 0:
        returnitem = heap[0]
        heap[0] = lastelt
        _siftup(heap, 0)
        return returnitem
    return lastelt


def heapreplace(heap, item):
    """Pop and return the smallest item, AND push item. One sift, not two.

    Note the order: this returns the old smallest even when `item` is smaller
    than it, so the result can be larger than anything left in the heap. That
    is CPython's contract and `heappushpop` is the other order.
    """
    returnitem = heap[0]
    heap[0] = item
    _siftup(heap, 0)
    return returnitem


def heappushpop(heap, item):
    """Push item, then pop and return the smallest -- the other order."""
    if len(heap) > 0 and heap[0] < item:
        item, heap[0] = heap[0], item
        _siftup(heap, 0)
    return item


def heapify(x):
    """Transform list x into a heap, in place, in linear time."""
    if not isinstance(x, list):
        raise TypeError(f"heapify() argument must be list, not {type(x).__name__}")
    n = len(x)
    i = n // 2 - 1
    while i >= 0:
        _siftup(x, i)
        i = i - 1


def nsmallest(n, iterable, key=None):
    """The n smallest elements, as a list, smallest first.

    Implemented by sorting rather than by a bounded heap: the heap version wins
    only when n is far smaller than the input, and being RIGHT about ties
    matters more here than being asymptotically better. `sorted` is stable, so
    equal elements come out in input order, which is what CPython's own
    documented behaviour for this function gives.
    """
    if n <= 0:
        return []
    items = list(iterable)
    if key is None:
        items.sort()
    else:
        items.sort(key=key)
    return items[:n]


def nlargest(n, iterable, key=None):
    """The n largest elements, as a list, largest first."""
    if n <= 0:
        return []
    items = list(iterable)
    if key is None:
        items.sort()
    else:
        items.sort(key=key)
    items.reverse()
    return items[:n]


def _down_max(heap: Any, startpos, pos):
    item = heap[pos]
    while pos > startpos:
        up = (pos - 1) >> 1
        if not heap[up] < item:
            break
        heap[pos] = heap[up]
        pos = up
    heap[pos] = item


def _up_max(heap: Any, pos):
    end = len(heap)
    start = pos
    item = heap[pos]
    child = 2 * pos + 1
    while child < end:
        right = child + 1
        if right < end and not heap[right] < heap[child]:
            child = right
        heap[pos] = heap[child]
        pos = child
        child = 2 * pos + 1
    heap[pos] = item
    _down_max(heap, start, pos)


def heapify_max(x: Any):
    for i in range(len(x) // 2 - 1, -1, -1):
        _up_max(x, i)


def heappush_max(heap: Any, item: Any):
    heap.append(item)
    _down_max(heap, 0, len(heap) - 1)


def heappop_max(heap: Any) -> Any:
    last = heap.pop()
    if not heap:
        return last
    top = heap[0]
    heap[0] = last
    _up_max(heap, 0)
    return top


def heapreplace_max(heap: Any, item: Any) -> Any:
    top = heap[0]
    heap[0] = item
    _up_max(heap, 0)
    return top


def heappushpop_max(heap: Any, item: Any) -> Any:
    if heap and item < heap[0]:
        top = heap[0]
        heap[0] = item
        _up_max(heap, 0)
        return top
    return item


class _Head:
    """The next item of one input of merge()."""

    def __init__(self, key: Any, order, item: Any, source: Any, reverse):
        self.key: Any = key
        self.order = order
        self.item: Any = item
        self.source: Any = source
        self.reverse = reverse

    def __lt__(self, other: Any):
        if self.reverse:
            if other.key < self.key:
                return True
            if self.key < other.key:
                return False
        else:
            if self.key < other.key:
                return True
            if other.key < self.key:
                return False
        return self.order < other.order


def merge(*iterables, key: Any = None, reverse=False) -> Any:
    """One sorted iterator over sorted inputs, reading each only as needed."""
    heads = []
    n = 0
    for it in iterables:
        source = iter(it)
        for x in source:
            heads.append(_Head(x if key is None else key(x), n, x, source, reverse))
            break
        n += 1
    heapify(heads)
    while heads:
        h: Any = heads[0]
        yield h.item
        done = True
        for x in h.source:
            heapreplace(heads, _Head(x if key is None else key(x), h.order, x, h.source, reverse))
            done = False
            break
        if done:
            heappop(heads)
