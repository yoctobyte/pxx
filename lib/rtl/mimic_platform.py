# SPDX-License-Identifier: 0BSD
"""platform for Nil Python, on Linux."""
from typing import NamedTuple
import os
import sys


class uname_result:
    _fields = ("system", "node", "release", "version", "machine")

    def __init__(self, system, node, release, version, machine):
        self.system = system
        self.node = node
        self.release = release
        self.version = version
        self.machine = machine

    @property
    def processor(self):
        return ""

    def _all(self):
        return (self.system, self.node, self.release, self.version, self.machine, "")

    def __iter__(self):
        return iter(self._all())

    def __len__(self):
        return 6

    def __getitem__(self, i):
        return self._all()[i]

    def __eq__(self, other):
        return tuple(self) == tuple(other)

    def __repr__(self):
        return ("uname_result(system=%r, node=%r, release=%r, version=%r, machine=%r)"
                % (self.system, self.node, self.release, self.version, self.machine))


_uname = [None]


def uname():
    if _uname[0] is None:
        u = os.uname()
        _uname[0] = uname_result(u.sysname, u.nodename, u.release, u.version, u.machine)
    return _uname[0]


def system():
    return uname().system


def node():
    return uname().node


def release():
    return uname().release


def version():
    return uname().version


def machine():
    return uname().machine


def processor():
    return ""


def platform(aliased=False, terse=False):
    u = uname()
    parts = [u.system, u.release] if terse else [u.system, u.release, u.machine]
    text = "-".join([p for p in parts if p])
    text = text.replace(" ", "_")
    for c in "/\\:;\"()":
        text = text.replace(c, "-")
    return text


def architecture(executable="", bits="", linkage=""):
    return (bits or ("64bit" if sys.maxsize > 2 ** 32 else "32bit"), linkage or "ELF")


def libc_ver(executable=None, lib="", version="", chunksize=16384):
    # a program built here carries no C library
    return (lib, version)


def mac_ver(release="", versioninfo=("", "", ""), machine=""):
    return (release, versioninfo, machine)


class IOSVersionInfo(NamedTuple):
    system: str
    release: str
    model: str
    is_simulator: bool


class AndroidVer(NamedTuple):
    release: str
    api_level: int
    manufacturer: str
    model: str
    device: str
    is_emulator: bool


def ios_ver(system="", release="", model="", is_simulator=False):
    return IOSVersionInfo(system, release, model, is_simulator)


def android_ver(release="", api_level=0, manufacturer="", model="", device="", is_emulator=False):
    return AndroidVer(release, api_level, manufacturer, model, device, is_emulator)


def win32_ver(release="", version="", csd="", ptype=""):
    return (release, version, csd, ptype)


def win32_edition():
    return None


def win32_is_iot():
    return False


def python_version():
    v = sys.version_info
    return "%d.%d.%d" % (v[0], v[1], v[2])


def python_version_tuple():
    return tuple(python_version().split("."))


def python_implementation():
    return "CPython"


def python_branch():
    return ""


def python_revision():
    return ""


def python_build():
    return ("", "")


def python_compiler():
    return "PXX"


def freedesktop_os_release():
    for path in ("/etc/os-release", "/usr/lib/os-release"):
        try:
            f = open(path)
        except OSError:
            continue
        info = {"NAME": "Linux", "ID": "linux", "PRETTY_NAME": "Linux"}
        with f:
            for line in f:
                line = line.strip()
                if not line or line[0] == "#" or "=" not in line:
                    continue
                key, value = line.split("=", 1)
                if len(value) > 1 and value[0] == value[-1] and value[0] in "\"'":
                    value = value[1:-1]
                out = ""
                i = 0
                while i < len(value):
                    if value[i] == "\\" and i + 1 < len(value):
                        i += 1
                    out += value[i]
                    i += 1
                info[key] = out
        return info
    raise OSError(2, "Unable to read files /etc/os-release, /usr/lib/os-release")
