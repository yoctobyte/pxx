# SPDX-License-Identifier: 0BSD
# importlib.abc: the base classes of loaders and finders.
from typing import Any

__all__ = ["Loader", "MetaPathFinder", "PathEntryFinder", "ResourceLoader", "InspectLoader", "ExecutionLoader", "FileLoader",
           "SourceLoader"]


class Loader:
    def create_module(self, spec: Any) -> Any:
        return None

    def load_module(self, fullname: Any) -> Any:
        raise ImportError("cannot load %r while the program runs" % (fullname,))


class MetaPathFinder:
    def invalidate_caches(self) -> None:
        pass


class PathEntryFinder:
    def invalidate_caches(self) -> None:
        pass


class ResourceLoader(Loader):
    def get_data(self, path: Any) -> Any:
        raise OSError(path)


class InspectLoader(Loader):
    def is_package(self, fullname: Any) -> Any:
        raise ImportError(fullname)

    def get_source(self, fullname: Any) -> Any:
        raise ImportError(fullname)


class ExecutionLoader(InspectLoader):
    def get_filename(self, fullname: Any) -> Any:
        raise ImportError(fullname)


class FileLoader(ExecutionLoader):
    def __init__(self, fullname: Any, path: Any):
        self.name: Any = fullname
        self.path: Any = path

    def get_filename(self, fullname: Any = None) -> Any:
        return self.path

    def get_data(self, path: Any) -> Any:
        with open(path, "rb") as f:
            return f.read()


class SourceLoader(ExecutionLoader):
    def path_mtime(self, path: Any) -> Any:
        raise OSError(path)

    def path_stats(self, path: Any) -> Any:
        return {"mtime": self.path_mtime(path)}
