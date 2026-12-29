---
summary: "sockets had its own TFDSet, fpFD_SET and fpSelect beside those of BaseUnix"
type: bug
prio: 70
track: B
---

# sockets had its own TFDSet, fpFD_SET and fpSelect beside those of BaseUnix

**Status: done 2026-12-29 (dupwt).** A program that uses both units took whichever came last, so Synapse stopped compiling when BaseUnix gained them (c0b2583f3a). They are gone from sockets, as in FPC. Rows: lib_synapse, lib_synapse_ssl, lib_synapse_transitive_unit, lib_tls.
