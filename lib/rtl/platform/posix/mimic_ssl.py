# SPDX-License-Identifier: 0BSD
# Python's `ssl`: the client side, TLS 1.3, over lib/rtl/tls13_native.pas.
#
# Certificates and the host name are always checked. A context that asks for
# less (CERT_NONE, check_hostname = False, _create_unverified_context) is
# refused when it is used, and so are the server's side and client certificates.
import base64
import os
import textwrap
from collections import namedtuple
from enum import IntEnum, IntFlag
from typing import Any

import _pxxtls
from _pxxtls import SSLSocket


class SSLError(OSError):
    pass


class SSLCertVerificationError(SSLError):
    pass


class SSLZeroReturnError(SSLError):
    pass


class SSLWantReadError(SSLError):
    pass


class SSLWantWriteError(SSLError):
    pass


class SSLSyscallError(SSLError):
    pass


class SSLEOFError(SSLError):
    pass


def _failed(why: str) -> None:
    if "certificate chain" in why or "trust store" in why:
        raise SSLCertVerificationError(1, "[SSL: CERTIFICATE_VERIFY_FAILED] certificate verify failed: " + why)
    raise SSLError(1, "[SSL] " + why)


_pxxtls.tls_on_error(_failed)
CertificateError = SSLCertVerificationError


class VerifyMode(IntEnum):
    CERT_NONE = 0
    CERT_OPTIONAL = 1
    CERT_REQUIRED = 2


class TLSVersion(IntEnum):
    MINIMUM_SUPPORTED = -2
    SSLv3 = 768
    TLSv1 = 769
    TLSv1_1 = 770
    TLSv1_2 = 771
    TLSv1_3 = 772
    MAXIMUM_SUPPORTED = -1


CERT_NONE = VerifyMode.CERT_NONE
CERT_OPTIONAL = VerifyMode.CERT_OPTIONAL
CERT_REQUIRED = VerifyMode.CERT_REQUIRED
PROTOCOL_TLS = PROTOCOL_SSLv23 = 2
PROTOCOL_TLSv1 = 3
PROTOCOL_TLSv1_1 = 4
PROTOCOL_TLSv1_2 = 5
PROTOCOL_TLS_CLIENT = 16
PROTOCOL_TLS_SERVER = 17
OP_ALL = 0x80000050
OP_NO_SSLv2 = 0
OP_NO_SSLv3 = 0x2000000
OP_NO_TLSv1 = 0x4000000
OP_NO_TLSv1_1 = 0x10000000
OP_NO_TLSv1_2 = 0x8000000
OP_NO_TLSv1_3 = 0x20000000
OP_NO_COMPRESSION = 0x20000
OP_NO_TICKET = 0x4000
OP_NO_RENEGOTIATION = 0x40000000
OP_CIPHER_SERVER_PREFERENCE = 0x400000
OP_SINGLE_DH_USE = 0
OP_SINGLE_ECDH_USE = 0
OP_IGNORE_UNEXPECTED_EOF = 0x80
OP_LEGACY_SERVER_CONNECT = 4
OP_ENABLE_MIDDLEBOX_COMPAT = 0x100000
VERIFY_DEFAULT = 0
VERIFY_CRL_CHECK_LEAF = 4
VERIFY_CRL_CHECK_CHAIN = 12
VERIFY_X509_STRICT = 32
VERIFY_X509_TRUSTED_FIRST = 32768
VERIFY_X509_PARTIAL_CHAIN = 524288
SSL_ERROR_SSL = 1
SSL_ERROR_WANT_READ = 2
SSL_ERROR_WANT_WRITE = 3
SSL_ERROR_WANT_X509_LOOKUP = 4
SSL_ERROR_SYSCALL = 5
SSL_ERROR_ZERO_RETURN = 6
SSL_ERROR_WANT_CONNECT = 7
SSL_ERROR_EOF = 8
HAS_SNI = True
HAS_ECDH = True
HAS_NPN = False
HAS_ALPN = False
HAS_SSLv2 = HAS_SSLv3 = HAS_TLSv1 = HAS_TLSv1_1 = HAS_TLSv1_2 = False
HAS_TLSv1_3 = True
HAS_NEVER_CHECK_COMMON_NAME = True
OPENSSL_VERSION = "pxx TLS 1.3"
OPENSSL_VERSION_INFO = (3, 0, 0, 0, 0)
OPENSSL_VERSION_NUMBER = 0x30000000
PEM_HEADER = "-----BEGIN CERTIFICATE-----"
PEM_FOOTER = "-----END CERTIFICATE-----"

DefaultVerifyPaths = namedtuple("DefaultVerifyPaths",
                                "cafile capath openssl_cafile_env openssl_cafile openssl_capath_env openssl_capath")
_BUNDLES = ["/etc/ssl/certs/ca-certificates.crt", "/etc/pki/tls/certs/ca-bundle.crt", "/etc/ssl/cert.pem"]


class Purpose:
    SERVER_AUTH = "1.3.6.1.5.5.7.3.1"
    CLIENT_AUTH = "1.3.6.1.5.5.7.3.2"


def get_default_verify_paths() -> Any:
    found: Any = os.environ.get("SSL_CERT_FILE")
    if found is None:
        for p in _BUNDLES:
            if os.path.isfile(p):
                found = p
                break
    return DefaultVerifyPaths(found, None, "SSL_CERT_FILE", _BUNDLES[0], "SSL_CERT_DIR", "/etc/ssl/certs")


def DER_cert_to_PEM_cert(der_cert_bytes: Any) -> str:
    text: str = base64.standard_b64encode(der_cert_bytes).decode("ascii")
    rows: list = [PEM_HEADER]
    for i in range(0, len(text), 64):
        rows.append(text[i:i + 64])
    rows.append(PEM_FOOTER + "\n")
    return "\n".join(rows)


def PEM_cert_to_DER_cert(pem_cert_string: str) -> bytes:
    if not pem_cert_string.startswith(PEM_HEADER):
        raise ValueError("Invalid PEM encoding; must start with %s" % PEM_HEADER)
    text = pem_cert_string.strip()
    if not text.endswith(PEM_FOOTER):
        raise ValueError("Invalid PEM encoding; must end with %s" % PEM_FOOTER)
    return base64.decodebytes(text[len(PEM_HEADER):-len(PEM_FOOTER)].encode("ascii"))


class SSLContext:
    sslsocket_class: Any = SSLSocket

    def __init__(self, protocol: Any = None):
        self.protocol: Any = PROTOCOL_TLS if protocol is None else protocol
        client = self.protocol == PROTOCOL_TLS_CLIENT
        self._check: bool = client
        self._mode: Any = CERT_REQUIRED if client else CERT_NONE
        self._files: list = []
        self._system: bool = False
        self._temp: list = []
        self.options: int = 2186412112
        self.verify_flags: int = VERIFY_X509_TRUSTED_FIRST
        self.minimum_version: Any = TLSVersion.TLSv1_2
        self.maximum_version: Any = TLSVersion.MAXIMUM_SUPPORTED
        self.post_handshake_auth: bool = False
        self.keylog_filename: Any = None
        self.sni_callback: Any = None

    @property
    def check_hostname(self) -> bool:
        return self._check

    @check_hostname.setter
    def check_hostname(self, value: Any) -> None:
        self._check = bool(value)
        if self._check and self._mode == CERT_NONE:
            self._mode = CERT_REQUIRED

    @property
    def verify_mode(self) -> Any:
        return self._mode

    @verify_mode.setter
    def verify_mode(self, value: Any) -> None:
        if value == CERT_NONE and self._check:
            raise ValueError("Cannot set verify_mode to CERT_NONE when check_hostname is enabled.")
        self._mode = VerifyMode(value)

    def load_verify_locations(self, cafile: Any = None, capath: Any = None, cadata: Any = None) -> None:
        if cafile is None and capath is None and cadata is None:
            raise TypeError("cafile, capath and cadata cannot be all omitted")
        if cafile is not None:
            name: str = os.fspath(cafile)
            with open(name, "rb") as f:
                if PEM_HEADER.encode() not in f.read():
                    raise SSLError(136, "[X509: NO_CERTIFICATE_OR_CRL_FOUND] no certificate or crl found")
            self._files.append(name)
        if capath is not None:
            for entry in sorted(os.listdir(capath)):
                self._files.append(os.path.join(capath, entry))
        if cadata is not None:
            text: str
            if isinstance(cadata, str):
                text = cadata
            else:
                text = DER_cert_to_PEM_cert(cadata)
            if PEM_HEADER not in text:
                raise SSLError(0, "no start line: cadata does not contain a certificate")
            import tempfile
            t: Any = tempfile.NamedTemporaryFile("w", suffix=".pem")
            t.write(text + "\n")
            t.flush()
            self._temp.append(t)
            self._files.append(t.name)

    def load_default_certs(self, purpose: Any = Purpose.SERVER_AUTH) -> None:
        self._system = True

    def set_default_verify_paths(self) -> None:
        self._system = True

    def set_ciphers(self, ciphers: Any) -> None:
        pass

    def set_alpn_protocols(self, alpn_protocols: Any) -> None:
        pass

    def set_ecdh_curve(self, name: Any) -> None:
        pass

    def load_cert_chain(self, certfile: Any, keyfile: Any = None, password: Any = None) -> None:
        with open(certfile, "rb"):
            pass
        raise NotImplementedError("ssl: load_cert_chain, neither a server nor client certificates")

    def wrap_socket(self, sock: Any, server_side: Any = False, do_handshake_on_connect: Any = True,
                    suppress_ragged_eofs: Any = True, server_hostname: Any = None, session: Any = None) -> Any:
        if server_side or self.protocol == PROTOCOL_TLS_SERVER:
            raise NotImplementedError("ssl: the server side")
        if self._check and not server_hostname:
            raise ValueError("check_hostname requires server_hostname")
        if self._mode == CERT_NONE or not self._check:
            raise NotImplementedError("ssl: a connection without checking the certificate and the host name")
        s: Any = _pxxtls.tls_wrap(sock, server_hostname, "\n".join(self._files), self._system)
        s.context = self
        s.server_hostname = server_hostname
        return s


def create_default_context(purpose: Any = Purpose.SERVER_AUTH, *, cafile: Any = None, capath: Any = None,
                           cadata: Any = None) -> Any:
    if purpose == Purpose.CLIENT_AUTH:
        return SSLContext(PROTOCOL_TLS_SERVER)
    c = SSLContext(PROTOCOL_TLS_CLIENT)
    if cafile or capath or cadata:
        c.load_verify_locations(cafile, capath, cadata)
    else:
        c.load_default_certs(purpose)
    return c


def _create_unverified_context(protocol: Any = None, *, cert_reqs: Any = CERT_NONE, check_hostname: Any = False,
                               purpose: Any = Purpose.SERVER_AUTH, certfile: Any = None, keyfile: Any = None,
                               cafile: Any = None, capath: Any = None, cadata: Any = None) -> Any:
    c = SSLContext(PROTOCOL_TLS_CLIENT)
    c.check_hostname = check_hostname
    c.verify_mode = cert_reqs
    return c


_create_default_https_context: Any = create_default_context


def RAND_bytes(n: int) -> bytes:
    return os.urandom(n)


def RAND_status() -> bool:
    return True


def RAND_add(s: Any, entropy: Any) -> None:
    pass


def get_server_certificate(addr: Any, ssl_version: Any = PROTOCOL_TLS_CLIENT, ca_certs: Any = None,
                           timeout: Any = None) -> str:
    raise NotImplementedError("ssl.get_server_certificate")
