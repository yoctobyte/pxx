# SPDX-License-Identifier: 0BSD
"""`multiprocessing.shared_memory`: a file under /dev/shm, mapped"""
from typing import Any
import mmap
import os
import secrets


class SharedMemory:
    def __init__(self, name: Any = None, create: Any = False, size: int = 0, *, track: Any = True):
        if size < 0:
            raise ValueError("'size' must be a positive integer")
        if create and size == 0:
            raise ValueError("'size' must be a positive number different from zero")
        flags = os.O_RDWR
        if create:
            flags |= os.O_CREAT | os.O_EXCL
        if name is None:
            if not create:
                raise ValueError("'name' can only be None if create=True")
            name = "psm_" + secrets.token_hex(4)
        self._name: Any = name
        self._path = "/dev/shm/" + name.lstrip("/")
        try:
            self._fd = os.open(self._path, flags, 0o600)
        except FileNotFoundError:
            raise FileNotFoundError(2, "No such file or directory", "/" + name.lstrip("/"))
        except FileExistsError:
            raise FileExistsError(17, "File exists", "/" + name.lstrip("/"))
        if create:
            os.ftruncate(self._fd, size)
        self._size = os.fstat(self._fd).st_size
        self._map: Any = mmap.mmap(self._fd, self._size)
        self._buf: Any = memoryview(self._map)

    @property
    def buf(self) -> Any:
        return self._buf

    @property
    def name(self) -> Any:
        return self._name

    @property
    def size(self) -> int:
        return self._size

    def close(self) -> None:
        if self._map is not None:
            self._buf = None
            self._map.close()
            self._map = None
        if self._fd >= 0:
            os.close(self._fd)
            self._fd = -1

    def unlink(self) -> None:
        os.unlink(self._path)

    def __reduce__(self) -> Any:
        return SharedMemory, (self._name, False, self._size)

    def __repr__(self) -> str:
        return "SharedMemory(%r, size=%d)" % (self._name, self._size)
