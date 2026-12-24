# SPDX-License-Identifier: 0BSD
"""graphlib for Nil Python."""


class CycleError(ValueError):
    pass


class TopologicalSorter:
    def __init__(self, graph=None):
        self._before = {}       # node -> how many of its predecessors are not done
        self._after = {}        # node -> its successors
        self._ready = None
        self._out = set()
        self._done = set()
        if graph is not None:
            for node, predecessors in graph.items():
                self.add(node, *predecessors)

    def _node(self, node):
        if node not in self._before:
            self._before[node] = 0
            self._after[node] = []

    def add(self, node, *predecessors):
        if self._ready is not None:
            raise ValueError("Nodes cannot be added after a call to prepare()")
        self._node(node)
        self._before[node] += len(predecessors)
        for p in predecessors:
            self._node(p)
            self._after[p].append(node)

    def prepare(self):
        if self._ready is not None and (self._out or self._done):
            raise ValueError("cannot prepare() after starting iteration")
        self._ready = [n for n, k in self._before.items() if k == 0]
        cycle = self._cycle()
        if cycle:
            raise CycleError("nodes are in a cycle", cycle)

    def _cycle(self):
        state = {}              # 1: on the path, 2: finished
        for start in self._after:
            if start in state:
                continue
            path = [start]
            at = [0]
            state[start] = 1
            while path:
                node = path[-1]
                i = at[-1]
                after = self._after[node]
                if i == len(after):
                    state[node] = 2
                    path.pop()
                    at.pop()
                    continue
                at[-1] = i + 1
                nxt = after[i]
                s = state.get(nxt, 0)
                if s == 1:
                    return path[path.index(nxt):] + [nxt]
                if s == 0:
                    state[nxt] = 1
                    path.append(nxt)
                    at.append(0)
        return None

    def _started(self):
        if self._ready is None:
            raise ValueError("prepare() must be called first")

    def get_ready(self):
        self._started()
        result = tuple(self._ready)
        self._ready = []
        for n in result:
            self._out.add(n)
        return result

    def is_active(self):
        self._started()
        return bool(self._ready) or bool(self._out)

    def __bool__(self):
        return self.is_active()

    def done(self, *nodes):
        self._started()
        for node in nodes:
            if node not in self._before:
                raise ValueError(f"node {node!r} was not added using add()")
            if node in self._done:
                raise ValueError(f"node {node!r} was already marked done")
            if node not in self._out:
                raise ValueError(f"node {node!r} was not passed out (still not ready)")
            self._out.discard(node)
            self._done.add(node)
            for s in self._after[node]:
                self._before[s] -= 1
                if self._before[s] == 0:
                    self._ready.append(s)

    def static_order(self):
        self.prepare()
        while self.is_active():
            nodes = self.get_ready()
            for n in nodes:
                yield n
            self.done(*nodes)
