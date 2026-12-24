# SPDX-License-Identifier: 0BSD
"""shelve: a dictionary of pickled objects over a dbm database."""
from typing import Any
import io
import collections.abc
import pickle
import dbm

__all__ = ["Shelf", "BsdDbShelf", "DbfilenameShelf", "open"]


class Shelf(collections.abc.MutableMapping):
    def __init__(self, dict: Any, protocol: Any = None, writeback: Any = False, keyencoding: Any = "utf-8"):
        self.dict: Any = dict
        if protocol is None:
            protocol = pickle.DEFAULT_PROTOCOL
        self._protocol: Any = protocol
        self.writeback: Any = writeback
        self.cache: Any = {}
        self.keyencoding: Any = keyencoding
        self._closed = False

    def _db(self) -> Any:
        if self._closed:
            raise ValueError("invalid operation on closed shelf")
        return self.dict

    def __iter__(self) -> Any:
        return iter([k.decode(self.keyencoding) for k in self._db().keys()])

    def __len__(self) -> int:
        return len(self._db())

    def __contains__(self, key: Any) -> bool:
        return key.encode(self.keyencoding) in self._db()

    def get(self, key: Any, default: Any = None) -> Any:
        if key.encode(self.keyencoding) in self._db():
            return self[key]
        return default

    def __getitem__(self, key: Any) -> Any:
        if key in self.cache:
            return self.cache[key]
        value: Any = pickle.loads(self._db()[key.encode(self.keyencoding)])
        if self.writeback:
            self.cache[key] = value
        return value

    def __setitem__(self, key: Any, value: Any) -> None:
        if self.writeback:
            self.cache[key] = value
        self._db()[key.encode(self.keyencoding)] = pickle.dumps(value, self._protocol)

    def __delitem__(self, key: Any) -> None:
        del self._db()[key.encode(self.keyencoding)]
        self.cache.pop(key, None)

    def __enter__(self) -> Any:
        return self

    def __exit__(self, type: Any, value: Any, traceback: Any) -> None:
        self.close()

    def close(self) -> None:
        if self._closed:
            return
        self.sync()
        if hasattr(self.dict, "close"):
            self.dict.close()
        self._closed = True

    def __del__(self) -> None:
        self.close()

    def sync(self) -> None:
        if self.writeback and self.cache:
            self.writeback = False
            for key in self.cache:
                self[key] = self.cache[key]
            self.writeback = True
            self.cache = {}
        if hasattr(self.dict, "sync"):
            self.dict.sync()


class BsdDbShelf(Shelf):
    def __init__(self, dict: Any, protocol: Any = None, writeback: Any = False, keyencoding: Any = "utf-8"):
        super().__init__(dict, protocol, writeback, keyencoding)


class DbfilenameShelf(Shelf):
    def __init__(self, filename: Any, flag: Any = "c", protocol: Any = None, writeback: Any = False):
        super().__init__(dbm.open(filename, flag), protocol, writeback)


def open(filename: Any, flag: Any = "c", protocol: Any = None, writeback: Any = False) -> Any:
    return DbfilenameShelf(filename, flag, protocol, writeback)
