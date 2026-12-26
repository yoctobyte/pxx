# SPDX-License-Identifier: 0BSD
# importlib.metadata: a compiled program has no installed distributions beside it.
from typing import Any

__all__ = ["PackageNotFoundError", "version", "metadata", "files", "requires", "entry_points", "distribution",
           "distributions"]


class PackageNotFoundError(ModuleNotFoundError):
    def __str__(self) -> str:
        return "No package metadata was found for " + str(self.args[0])

    @property
    def name(self) -> Any:
        return self.args[0]


def distribution(distribution_name: str) -> Any:
    if not distribution_name:
        raise ValueError("A distribution name is required.")
    raise PackageNotFoundError(distribution_name)


def version(distribution_name: str) -> str:
    distribution(distribution_name)
    return ""


def metadata(distribution_name: str) -> Any:
    return distribution(distribution_name)


def files(distribution_name: str) -> Any:
    return distribution(distribution_name)


def requires(distribution_name: str) -> Any:
    return distribution(distribution_name)


def distributions(**kw: Any) -> Any:
    return iter([])


def entry_points(**params: Any) -> Any:
    return ()
