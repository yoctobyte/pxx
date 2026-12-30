---
track: N
prio: 50
type: bug
status: done
owner: ""
created: 2026-12-28
found-by: writing the reference pages of the Python modules
blocked-by: []
tags: [nilpy, urequests, ssl]
summary: "import urequests is refused on Linux: it calls ssl.wrap_socket, which the posix ssl module does not have. The import guard only covered a platform without ssl."
---

# `import urequests` does not compile on Linux

```python
import urequests
print(urequests.get)
```

master 73c375b154, x86-64:

```
pascal26:115: error: no member wrap_socket came of the qualifier ssl
  in: lib/rtl/mimic_urequests.py
```

`_connect_tls` guards `import ssl` with `except ImportError`, for platforms with
no TLS backend. Linux has an `ssl` now (`platform/posix/mimic_ssl.py`), written
after CPython 3.14's, which has no `wrap_socket`; only the ESP one does. Plain
`http://` is lost with it.

Wanted: on Linux use `ssl.create_default_context().wrap_socket(s,
server_hostname=host)`. That checks the certificate, which MicroPython's default
does not; the posix `ssl` refuses CERT_NONE on purpose. And a test that compiles
`import urequests` on x86-64. `docs/targets/nil-python.md` lists the module as
building for Linux.

## Log
- 2026-12-30 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
