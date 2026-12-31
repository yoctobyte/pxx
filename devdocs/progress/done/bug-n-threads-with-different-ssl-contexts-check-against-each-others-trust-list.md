---
slug: bug-n-threads-with-different-ssl-contexts-check-against-each-others-trust-list
track: N
prio: 95
type: bug
blocked-by: []
status: done
created: 2026-12-31
summary: "The certificates to trust were one variable of the process (truststore.TrustFiles, TrustSystem), set for the time of a handshake. Under --threadsafe a handshake in another thread took that list: a server whose issuer the context does not trust was accepted, and a trusted one refused. A context without any certificates trusted the system's."
---

# N: threads with different ssl contexts check against each other's trust list

Six threads, three with a context that trusts the server's issuer and three with
one that does not, twelve connections each: up to 36 of the 36 connections that
had to be refused were accepted (test/lib_tls_threads.npy, `make aio-tls-devtest`).
Programs with one thread, or with one trust list for all threads, are not
affected by this. Second fault, without threads: `ssl.SSLContext(PROTOCOL_TLS_CLIENT)`
with nothing loaded checked against the system's roots; CPython trusts nothing then.

The choice is a record of the caller now, and a pointer to it per thread
(`truststore.TrustChoice`); nil is the system's roots. The reason of a failure
(`Tls13NativeLastError`) had the same shape and goes to the caller as well.

Resolved in commit PENDING-COMMIT.
