# SPDX-License-Identifier: 0BSD
# sysconfig: the plain posix layout under sys.prefix.
import os
import sys
from typing import Any

_NAMES = ("stdlib", "platstdlib", "purelib", "platlib", "include", "scripts", "data")


def get_python_version() -> str:
    return "%d.%d" % (sys.version_info[0], sys.version_info[1])


def get_platform() -> str:
    u = os.uname()
    return u.sysname.lower() + "-" + u.machine


def get_path_names() -> tuple:
    return _NAMES


def get_scheme_names() -> tuple:
    return ("posix_prefix", "posix_user")


def get_default_scheme() -> str:
    return "posix_prefix"


def get_preferred_scheme(key: str) -> str:
    if key == "user":
        return "posix_user"
    return "posix_prefix"


def get_paths(scheme: Any = None, vars: Any = None, expand: Any = True) -> dict:
    if scheme is None:
        scheme = "posix_prefix"
    if scheme not in get_scheme_names():
        raise KeyError(scheme)
    base: str = os.path.join(os.path.expanduser("~"), ".local") if scheme == "posix_user" else sys.prefix
    if vars is not None and "base" in vars:
        base = vars["base"]
    v = "/python" + get_python_version()
    lib = base + "/lib" + v
    out: Any = {"stdlib": lib, "platstdlib": lib, "purelib": lib + "/site-packages", "platlib": lib + "/site-packages",
                "include": base + "/include" + v, "scripts": base + "/bin", "data": base}
    return out


def get_path(name: str, scheme: Any = None, vars: Any = None, expand: Any = True) -> str:
    return get_paths(scheme, vars, expand)[name]


_vars: Any = None


def get_config_vars(*args: Any) -> Any:
    global _vars
    if _vars is None:
        ver = get_python_version()
        short = ver.replace(".", "")
        abi = "cpython-" + short + "-" + os.uname().machine + "-linux-gnu"
        _vars = {"prefix": sys.prefix, "exec_prefix": sys.prefix, "base": sys.prefix, "installed_base": sys.prefix,
                 "platbase": sys.prefix, "installed_platbase": sys.prefix, "py_version": ver + ".0",
                 "py_version_short": ver, "py_version_nodot": short, "platlibdir": "lib", "abiflags": "",
                 "userbase": os.path.join(os.path.expanduser("~"), ".local"), "SOABI": abi,
                 "EXT_SUFFIX": "." + abi + ".so", "SHLIB_SUFFIX": ".so", "EXE": "", "VERSION": ver,
                 "Py_GIL_DISABLED": 0, "Py_DEBUG": 0}
    if args:
        out = []
        for a in args:
            out.append(_vars.get(a))
        return out
    return _vars


def get_config_var(name: str) -> Any:
    return get_config_vars().get(name)


def is_python_build(check_home: Any = None) -> bool:
    return False
