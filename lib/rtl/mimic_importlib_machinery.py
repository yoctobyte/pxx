# SPDX-License-Identifier: 0BSD
# importlib.machinery. A compiled program imports nothing while it runs: the
# finders find nothing, a SourceFileLoader reads its file, and executes it when
# the program names exec_module (_pxximpexec).
from importlib.util import ModuleSpec, _FileLoader
from typing import Any

SOURCE_SUFFIXES: Any = [".py"]
BYTECODE_SUFFIXES: Any = [".pyc"]
DEBUG_BYTECODE_SUFFIXES: Any = [".pyc"]
OPTIMIZED_BYTECODE_SUFFIXES: Any = [".pyc"]
EXTENSION_SUFFIXES: Any = [".abi3.so", ".so"]


def all_suffixes() -> Any:
    return SOURCE_SUFFIXES + BYTECODE_SUFFIXES + EXTENSION_SUFFIXES


class SourceFileLoader(_FileLoader):
    pass


class SourcelessFileLoader(_FileLoader):
    def get_source(self, fullname: Any = None) -> Any:
        return None


class ExtensionFileLoader(_FileLoader):
    def get_source(self, fullname: Any = None) -> Any:
        return None


class NamespaceLoader:
    def __init__(self, name: Any, path: Any, path_finder: Any = None):
        self.name: Any = name
        self.path: Any = path

    def is_package(self, fullname: Any) -> bool:
        return True


class PathFinder:
    @staticmethod
    def find_spec(fullname: Any, path: Any = None, target: Any = None) -> Any:
        return None

    @staticmethod
    def invalidate_caches() -> None:
        pass


class BuiltinImporter:
    @staticmethod
    def find_spec(fullname: Any, path: Any = None, target: Any = None) -> Any:
        return None


class FrozenImporter:
    @staticmethod
    def find_spec(fullname: Any, path: Any = None, target: Any = None) -> Any:
        return None


class FileFinder:
    def __init__(self, path: Any, *loader_details: Any):
        self.path: Any = path or "."

    def find_spec(self, fullname: Any, target: Any = None) -> Any:
        return None

    def invalidate_caches(self) -> None:
        pass
