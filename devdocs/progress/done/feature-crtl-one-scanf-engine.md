---
summary: "sscanf and fscanf were two engines with different gaps"
type: feature
prio: 55
track: C
---

# sscanf and fscanf were two engines with different gaps

**Status: done 2026-12-29 (dupwt).** One engine reads a string or a stream. New: the lengths z, j, t and q (%zu was a matching failure), %llu above the signed maximum (it saturated), %p, %a in sscanf, inf and nan, %ls, %lc and %l[ (they stored bytes), %ms and %m[ (POSIX). An incomplete %3c and the end of input are reported as glibc does. The test compares 877 lines with glibc.
