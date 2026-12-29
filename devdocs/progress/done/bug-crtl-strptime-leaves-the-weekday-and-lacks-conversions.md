---
summary: "crtl: strptime left tm_wday and tm_yday alone and lacked a dozen conversions"
type: bug
prio: 45
track: C
---

# crtl: strptime left tm_wday and tm_yday alone and lacked a dozen conversions

**Status: done 2026-12-29 (dupwt).** %Y-%m-%d gave Sunday, day 1; %d took 99; %p before %I was lost; %s, %z, %Z, %r, %U, %W, %u, %w, %k, %l, %x, %X, %G, %g, %V and the flags were refused. Compared with glibc on 3970 pairs on five targets.
