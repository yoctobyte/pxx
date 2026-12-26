# SPDX-License-Identifier: 0BSD
# smtplib with TLS, for a file that names SMTP_SSL or starttls: the rest of
# smtplib does without the TLS client. A call without a context checks the
# server's certificate, which CPython does only when it is given one.
import smtplib
import ssl
from smtplib import *
from typing import Any

SMTP_PORT = smtplib.SMTP_PORT
SMTP_SSL_PORT = smtplib.SMTP_SSL_PORT
LMTP_PORT = smtplib.LMTP_PORT
CRLF = "\r\n"


class SMTP(smtplib.SMTP):
    def starttls(self, *, context: Any = None) -> Any:
        self.ehlo_or_helo_if_needed()
        if not self.has_extn("starttls"):
            raise smtplib.SMTPNotSupportedError("STARTTLS extension not supported by server.")
        resp, reply = self.docmd("STARTTLS")
        if resp != 220:
            raise smtplib.SMTPResponseException(resp, reply)
        if context is None:
            context = ssl.create_default_context()
        self.sock = context.wrap_socket(self.sock, server_hostname=self._host)
        self.file = None
        self.helo_resp = None
        self.ehlo_resp = None
        self.esmtp_features = {}
        self.does_esmtp = False
        return resp, reply


class SMTP_SSL(SMTP):
    default_port = SMTP_SSL_PORT

    def __init__(self, host: Any = "", port: Any = 0, local_hostname: Any = None, *, timeout: Any = smtplib._UNSET,
                 source_address: Any = None, context: Any = None):
        if context is None:
            context = ssl.create_default_context()
        self.context: Any = context
        SMTP.__init__(self, host, port, local_hostname, timeout, source_address)

    def _get_socket(self, host: Any, port: Any, timeout: Any) -> Any:
        plain: Any = super()._get_socket(host, port, timeout)
        return self.context.wrap_socket(plain, server_hostname=self._host)
