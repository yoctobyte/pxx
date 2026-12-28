---
summary: "Unit zstream"
type: bug
prio: 45
track: P
---

# Unit zstream

**Status: fixed 2026-12-28 (dupwt).** TCompressionStream, TDecompressionStream, TGZFileStream over our zlib. The data is held in memory: a compression stream writes when it is freed, a decompression stream reads its source on the first Read and leaves it standing after the compressed data. zlib has InflateFrom for that.
