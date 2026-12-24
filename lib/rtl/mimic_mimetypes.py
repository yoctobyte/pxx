# SPDX-License-Identifier: 0BSD
"""Guessing a file's media type from its name, and back."""
import os

knownfiles = ["/etc/mime.types", "/etc/httpd/mime.types", "/etc/httpd/conf/mime.types",
              "/etc/apache/mime.types", "/etc/apache2/mime.types",
              "/usr/local/etc/httpd/conf/mime.types", "/usr/local/lib/netscape/mime.types",
              "/usr/local/etc/mime.types"]
inited = False
suffix_map = {".svgz": ".svg.gz", ".tgz": ".tar.gz", ".taz": ".tar.gz", ".tz": ".tar.gz",
              ".tbz2": ".tar.bz2", ".txz": ".tar.xz"}
encodings_map = {".gz": "gzip", ".Z": "compress", ".bz2": "bzip2", ".xz": "xz", ".br": "br"}
types_map = {}
common_types = {".rtf": "application/rtf", ".jpg": "image/jpg", ".mid": "audio/midi",
                ".midi": "audio/midi", ".pct": "image/pict", ".pic": "image/pict",
                ".pict": "image/pict", ".webp": "image/webp", ".xul": "text/xul"}

# The registered types, in the order guess_extension prefers.
_TABLE = """
text/javascript js mjs
application/dicom dcm
application/epub+zip epub
application/gzip gz
application/json json
application/manifest+json webmanifest
application/msword doc dot wiz
application/n-quads nq
application/n-triples nt
application/octet-stream bin a dll exe o obj so
application/oda oda
application/ogg ogx
application/pdf pdf
application/pkcs7-mime p7c
application/postscript ps ai eps
application/trig trig
application/vnd.apple.mpegurl m3u m3u8
application/vnd.ms-excel xls xlb
application/vnd.ms-fontobject eot
application/vnd.ms-powerpoint ppt pot ppa pps pwz
application/vnd.oasis.opendocument.graphics odg
application/vnd.oasis.opendocument.presentation odp
application/vnd.oasis.opendocument.spreadsheet ods
application/vnd.oasis.opendocument.text odt
application/vnd.openxmlformats-officedocument.presentationml.presentation pptx
application/vnd.openxmlformats-officedocument.spreadsheetml.sheet xlsx
application/vnd.openxmlformats-officedocument.wordprocessingml.document docx
application/vnd.rar rar
application/wasm wasm
application/x-7z-compressed 7z
application/x-bcpio bcpio
application/x-cpio cpio
application/x-csh csh
application/x-dvi dvi
application/x-gtar gtar
application/x-hdf hdf
application/x-hdf5 h5
application/x-latex latex
application/x-mif mif
application/x-netcdf cdf nc
application/x-pkcs12 p12 pfx
application/x-pn-realaudio ram
application/x-python-code pyc pyo
application/x-sh sh
application/x-shar shar
application/x-shockwave-flash swf
application/x-sv4cpio sv4cpio
application/x-sv4crc sv4crc
application/x-tar tar
application/x-tcl tcl
application/x-tex tex
application/x-texinfo texi texinfo
application/x-troff roff t tr
application/x-troff-man man
application/x-troff-me me
application/x-troff-ms ms
application/x-ustar ustar
application/x-wais-source src
application/xml xsl rdf wsdl xpdl
application/yaml yaml yml
application/zip zip
audio/3gpp 3gp 3gpp
audio/3gpp2 3g2 3gpp2
audio/aac aac adts loas ass
audio/basic au snd
audio/flac flac
audio/matroska mka
audio/mp4 m4a
audio/mpeg mp3 mp2
audio/ogg opus oga ogg
audio/vnd.wave wav
audio/x-aiff aif aifc aiff
audio/x-pn-realaudio ra
font/otf otf
font/ttf ttf
font/woff woff
font/woff2 woff2
image/avif avif
image/bmp bmp
image/emf emf
image/fits fits
image/g3fax g3
image/gif gif
image/ief ief
image/jp2 jp2
image/jpeg jpg jpe jpeg
image/jpm jpm
image/jpx jpx
image/heic heic
image/heif heif
image/png png
image/svg+xml svg
image/t38 t38
image/tiff tiff tif
image/tiff-fx tfx
image/vnd.microsoft.icon ico
image/webp webp
image/wmf wmf
image/x-cmu-raster ras
image/x-portable-anymap pnm
image/x-portable-bitmap pbm
image/x-portable-graymap pgm
image/x-portable-pixmap ppm
image/x-rgb rgb
image/x-xbitmap xbm
image/x-xpixmap xpm
image/x-xwindowdump xwd
message/rfc822 eml mht mhtml nws
model/gltf-binary glb
model/gltf+json gltf
model/mtl mtl
model/stl stl
text/css css
text/csv csv
text/html html htm shtml
text/markdown md markdown
text/n3 n3
text/plain txt bat c h ksh pl srt
text/richtext rtx
text/rtf rtf
text/tab-separated-values tsv
text/vtt vtt
text/x-python py
text/x-rst rst
text/x-setext etx
text/x-sgml sgm sgml
text/x-vcard vcf
text/xml xml
video/matroska mkv
video/matroska-3d mk3d
video/mp4 mp4
video/mpeg mpeg m1v mpa mpe mpg
video/ogg ogv
video/quicktime mov qt
video/vnd.avi avi
video/webm webm
video/x-flv flv
video/x-m4v m4v
video/x-ms-wmv wmv
video/x-sgi-movie movie
"""


class MimeTypes:
    """One table of types; the module's functions use a shared one."""

    def __init__(self, filenames=(), strict=True):
        if not inited:
            init()
        self.encodings_map = dict(encodings_map)
        self.suffix_map = dict(suffix_map)
        self.types_map = ({}, {})
        self.types_map_inv = ({}, {})
        for ext in types_map:
            self.add_type(types_map[ext], ext, True)
        for ext in common_types:
            self.add_type(common_types[ext], ext, False)
        for name in filenames:
            self.read(name, strict)

    def add_type(self, type, ext, strict=True):
        if not type:
            return
        i = 1 if strict else 0
        self.types_map[i][ext] = type
        exts = self.types_map_inv[i].setdefault(type, [])
        if ext not in exts:
            exts.append(ext)

    def guess_type(self, url, strict=True):
        name = os.fspath(url)
        colon = name.find(":")
        if colon > 1 and name[:colon].replace("+", "").replace("-", "").replace(".", "").isalnum():
            if name[:colon].lower() == "data":
                comma = name.find(",")
                if comma < 0:
                    return None, None
                kind = name[5:comma].split(";")[0]
                if "=" in kind or "/" not in kind:
                    kind = "text/plain"
                return kind, None
            name = name[colon + 1:]
            if name[:2] == "//":
                slash = name.find("/", 2)
                if slash < 0:
                    return None, None
                name = name[slash:]
            name = name.split("?")[0].split("#")[0]
        return self.guess_file_type(name, strict=strict)

    def guess_file_type(self, path, *, strict=True):
        base, ext = os.path.splitext(os.fspath(path))
        while ext.lower() in self.suffix_map:
            base, ext = os.path.splitext(base + self.suffix_map[ext.lower()])
        encoding = None
        if ext in self.encodings_map:
            encoding = self.encodings_map[ext]
            base, ext = os.path.splitext(base)
        ext = ext.lower()
        if ext in self.types_map[1]:
            return self.types_map[1][ext], encoding
        if not strict and ext in self.types_map[0]:
            return self.types_map[0][ext], encoding
        return None, encoding

    def guess_all_extensions(self, type, strict=True):
        type = type.lower()
        out = list(self.types_map_inv[1].get(type, []))
        if not strict:
            for ext in self.types_map_inv[0].get(type, []):
                if ext not in out:
                    out.append(ext)
        return out

    def guess_extension(self, type, strict=True):
        exts = self.guess_all_extensions(type, strict)
        return exts[0] if exts else None

    def read(self, filename, strict=True):
        with open(filename) as f:
            self.readfp(f, strict)

    def readfp(self, fp, strict=True):
        for line in fp.read().split("\n"):
            words = line.split("#")[0].split()
            for suffix in words[1:]:
                self.add_type(words[0], "." + suffix, strict)


_db = None


def init(files=None):
    global inited, _db
    inited = True
    if files is None or _db is None:
        for line in _TABLE.split("\n"):
            words = line.split()
            for suffix in words[1:]:
                types_map["." + suffix] = words[0]
        db = MimeTypes()
        names = list(knownfiles)
    else:
        db = _db
        names = []
    if files is not None:
        names.extend(files)
    for name in names:
        if os.path.isfile(name):
            db.read(name)
    types_map.update(db.types_map[1])
    _db = db


def _shared():
    if _db is None:
        init()
    return _db


def guess_type(url, strict=True):
    return _shared().guess_type(url, strict)


def guess_file_type(path, *, strict=True):
    return _shared().guess_file_type(path, strict=strict)


def guess_all_extensions(type, strict=True):
    return _shared().guess_all_extensions(type, strict)


def guess_extension(type, strict=True):
    return _shared().guess_extension(type, strict)


def add_type(type, ext, strict=True):
    _shared().add_type(type, ext, strict)


def read_mime_types(file):
    if not os.path.isfile(file):
        return None
    db = MimeTypes()
    db.read(file, True)
    return db.types_map[1]
