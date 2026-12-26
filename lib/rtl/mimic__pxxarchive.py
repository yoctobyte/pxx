# SPDX-License-Identifier: 0BSD
# shutil's archives. PySubModSplit takes the names from here, so that `import
# shutil` for a copy does not bring tarfile and zipfile in.
import os
import tarfile
import zipfile
from typing import Any

from shutil import Error


class ReadError(OSError):
    pass


class RegistryError(Exception):
    pass


def _parent(path: str, dry_run: Any, logger: Any) -> None:
    up = os.path.dirname(path)
    if up and not os.path.exists(up):
        if logger is not None:
            logger.info("creating %s", up)
        if not dry_run:
            os.makedirs(up)


def _tar(base_name: str, base_dir: str, kind: str, root_dir: Any, dry_run: Any, owner: Any, group: Any,
         logger: Any) -> str:
    ext: str = {"": "", "gz": ".gz", "bz2": ".bz2", "xz": ".xz"}[kind]
    name = base_name + ".tar" + ext
    _parent(name, dry_run, logger)
    if logger is not None:
        logger.info("Creating tar archive")
    uid = -1
    gid = -1
    if owner is not None:
        import pwd
        try:
            uid = pwd.getpwnam(owner).pw_uid
        except KeyError:
            uid = -1
    if group is not None:
        import grp
        try:
            gid = grp.getgrnam(group).gr_gid
        except KeyError:
            gid = -1

    def owned(info: Any) -> Any:
        if gid >= 0:
            info.gid = gid
            info.gname = group
        if uid >= 0:
            info.uid = uid
            info.uname = owner
        return info

    if not dry_run:
        t: Any = tarfile.open(name, "w|" + kind)
        try:
            src = base_dir if root_dir is None else os.path.join(root_dir, base_dir)
            t.add(src, base_dir, filter=owned)
        finally:
            t.close()
    return os.path.abspath(name) if root_dir is not None else name


def _zip(base_name: str, base_dir: str, root_dir: Any, dry_run: Any, logger: Any) -> str:
    name = base_name + ".zip"
    _parent(name, dry_run, logger)
    if logger is not None:
        logger.info("creating '%s' and adding '%s' to it", name, base_dir)
    if not dry_run:
        z: Any = zipfile.ZipFile(name, "w", compression=zipfile.ZIP_DEFLATED)
        try:
            top = os.path.normpath(base_dir)
            start = top if root_dir is None else os.path.normpath(os.path.join(root_dir, base_dir))
            if top != os.curdir:
                _put(z, start, top, logger)
            for path, dirs, files in os.walk(start):
                arc = path if root_dir is None else os.path.relpath(path, root_dir)
                for d in sorted(dirs):
                    _put(z, os.path.join(path, d), os.path.normpath(os.path.join(arc, d)), logger)
                for f in files:
                    p = os.path.join(path, f)
                    if os.path.isfile(p):
                        _put(z, p, os.path.normpath(os.path.join(arc, f)), logger)
        finally:
            z.close()
    return os.path.abspath(name) if root_dir is not None else name


def _put(z: Any, path: str, arc: str, logger: Any) -> None:
    z.write(path, arc)
    if logger is not None:
        logger.info("adding '%s'", path)


_TAR: Any = {"tar": "", "gztar": "gz", "bztar": "bz2", "xztar": "xz"}

# name: (function, its extra arguments, what it is)
_FORMATS: Any = {
    "tar": (None, [], "uncompressed tar file"),
    "gztar": (None, [], "gzip'ed tar-file"),
    "bztar": (None, [], "bzip2'ed tar-file"),
    "xztar": (None, [], "xz'ed tar-file"),
    "zip": (None, [], "ZIP file"),
}


def get_archive_formats() -> list:
    return sorted([(k, v[2]) for k, v in _FORMATS.items()])


def register_archive_format(name: str, function: Any, extra_args: Any = None, description: str = "") -> None:
    if extra_args is None:
        extra_args = []
    if not callable(function):
        raise TypeError("The %s object is not callable" % (function,))
    if not isinstance(extra_args, (tuple, list)):
        raise TypeError("extra_args needs to be a sequence")
    for e in extra_args:
        if not isinstance(e, (tuple, list)) or len(e) != 2:
            raise TypeError("extra_args elements are : (arg_name, value)")
    _FORMATS[name] = (function, extra_args, description)


def unregister_archive_format(name: str) -> None:
    del _FORMATS[name]


def make_archive(base_name: Any, format: str, root_dir: Any = None, base_dir: Any = None, verbose: Any = 0,
                 dry_run: Any = 0, owner: Any = None, group: Any = None, logger: Any = None) -> str:
    """Pack base_dir, seen from root_dir; the name of the file."""
    if format not in _FORMATS:
        raise ValueError("unknown archive format '%s'" % format)
    func, extra, _what = _FORMATS[format]
    if base_dir is None:
        base_dir = os.curdir
    base: str = os.fspath(base_name)
    if func is None:
        if root_dir is not None:
            root_dir = os.fspath(root_dir)
            os.stat(root_dir)
            if not os.path.isdir(root_dir):
                raise NotADirectoryError(20, "Not a directory", root_dir)
        if format == "zip":
            return _zip(base, base_dir, root_dir, dry_run, logger)
        return _tar(base, base_dir, _TAR[format], root_dir, dry_run, owner, group, logger)
    kw: Any = {"dry_run": dry_run, "logger": logger, "owner": owner, "group": group}
    for k, v in extra:
        kw[k] = v
    if root_dir is None:
        return func(base, base_dir, **kw)
    # one that knows nothing of a root is run inside it
    here = os.getcwd()
    base = os.path.abspath(base)
    if not dry_run:
        os.chdir(root_dir)
    try:
        return func(base, base_dir, **kw)
    finally:
        os.chdir(here)


# name: (extensions, function, its extra arguments, what it is)
_UNPACK: Any = {
    "tar": ([".tar"], None, [], "uncompressed tar file"),
    "gztar": ([".tar.gz", ".tgz"], None, [], "gzip'ed tar-file"),
    "bztar": ([".tar.bz2", ".tbz2"], None, [], "bzip2'ed tar-file"),
    "xztar": ([".tar.xz", ".txz"], None, [], "xz'ed tar-file"),
    "zip": ([".zip"], None, [], "ZIP file"),
}


def get_unpack_formats() -> list:
    return sorted([(k, v[0], v[3]) for k, v in _UNPACK.items()])


def register_unpack_format(name: str, extensions: Any, function: Any, extra_args: Any = None,
                           description: str = "") -> None:
    if extra_args is None:
        extra_args = []
    for n, v in _UNPACK.items():
        for ext in extensions:
            if ext in v[0]:
                raise RegistryError('%s is already registered for "%s"' % (ext, n))
    if not callable(function):
        raise TypeError("The registered function must be a callable")
    _UNPACK[name] = (extensions, function, extra_args, description)


def unregister_unpack_format(name: str) -> None:
    del _UNPACK[name]


def _unzip(filename: str, extract_dir: str) -> None:
    if not zipfile.is_zipfile(filename):
        raise ReadError("%s is not a zip file" % filename)
    z: Any = zipfile.ZipFile(filename)
    try:
        for info in z.infolist():
            name: str = info.filename
            if name.startswith("/") or ".." in name:
                continue
            target = os.path.join(extract_dir, *name.split("/"))
            if not target:
                continue
            up = os.path.dirname(target)
            if not os.path.isdir(up):
                os.makedirs(up)
            if not name.endswith("/"):
                with z.open(name, "r") as src:
                    with open(target, "wb") as dst:
                        while True:
                            some: Any = src.read(65536)
                            if not some:
                                break
                            dst.write(some)
    finally:
        z.close()


def _untar(filename: str, extract_dir: str, filter: Any) -> None:
    t: Any = None
    try:
        t = tarfile.open(filename)
    except tarfile.TarError:
        raise ReadError("%s is not a compressed or uncompressed tar file" % filename)
    try:
        if filter is None:
            t.extractall(extract_dir)
        else:
            t.extractall(extract_dir, filter=filter)
    finally:
        t.close()


def unpack_archive(filename: Any, extract_dir: Any = None, format: Any = None, *, filter: Any = None) -> None:
    if extract_dir is None:
        extract_dir = os.getcwd()
    extract_dir = os.fspath(extract_dir)
    filename = os.fspath(filename)
    if format is None:
        for n, v in _UNPACK.items():
            for ext in v[0]:
                if filename.endswith(ext):
                    format = n
        if format is None:
            raise ReadError("Unknown archive format '%s'" % filename)
    elif format not in _UNPACK:
        raise ValueError("Unknown unpack format '%s'" % format)
    exts, func, extra, _what = _UNPACK[format]
    if func is not None:
        kw: Any = dict(extra)
        if filter is not None:
            kw["filter"] = filter
        func(filename, extract_dir, **kw)
    elif format == "zip":
        _unzip(filename, extract_dir)
    else:
        _untar(filename, extract_dir, filter)
