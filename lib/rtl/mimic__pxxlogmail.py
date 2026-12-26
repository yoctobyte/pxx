# SPDX-License-Identifier: 0BSD
# What SMTPHandler of logging.handlers sends with; imported by a file that names it.
import email.utils
import logging.handlers
import smtplib
from email.message import EmailMessage
from typing import Any


def _send(h: Any, record: Any) -> None:
    if h.username and h.secure is not None:
        raise NotImplementedError("SMTPHandler: secure= is not supported by this build")
    m = EmailMessage()
    m["From"] = h.fromaddr
    m["To"] = ",".join(h.toaddrs)
    m["Subject"] = h.getSubject(record)
    m["Date"] = email.utils.localtime()
    m.set_content(h.format(record))
    smtp = smtplib.SMTP(h.mailhost, h.mailport or smtplib.SMTP_PORT, timeout=h.timeout)
    if h.username:
        smtp.login(h.username, h.password)
    smtp.send_message(m)
    smtp.quit()


logging.handlers._set_mailer(_send)
