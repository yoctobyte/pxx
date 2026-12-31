---
slug: bug-b-the-pascal-unit-dns-hides-behind-a-python-package-of-that-name
title: "a NilPy program that imports dnspython cannot use socket: mimic_socket's `uses dns` finds the Python package `dns`"
track: B
type: bug
prio: 35
status: backlog
owner: ""
created: 2026-12-31
found-by: nilpy2
tags: [nilpy, libraries, dnspython]
blocked-by: []
summary: "`import dns.name` (dnspython) registers a unit `dns`. lib/rtl/mimic_socket.pas says `uses pylib, sysutils, platform, dns, dns_wire_core`, and gets that unit instead of lib/rtl/dns.pas: `undefined variable (DnsResolveHost)`. The unit names of the Pascal library and of Python packages share one table."
---

# What happens

```python
import dns.name
print(dns.name.from_text("www.dnspython.org"))
```

with dnspython on the unit path stops in `lib/rtl/mimic_socket.pas`, where
`DnsResolveHost` is undefined.

# Two ways out

- The resolver of `uses` in a Pascal unit of `lib/rtl` prefers the `.pas` beside
  it, and the two units get different keys. That also covers the next name.
- `dns.pas` keeps its name for Pascal programs and becomes a thin unit over
  `dns_resolve.pas`, which the units of the library use (http, sockets,
  netconnect, netdb, mimic_socket, dns_async). Smaller, and only for this name.
