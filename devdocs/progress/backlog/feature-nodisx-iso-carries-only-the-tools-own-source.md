---
title: "Nodisx: mkiso-tree.sh puts only the tools' own source on the ISO; the other recipes fetch on site"
status: backlog
owner: claude-dupwt
prio: 40
area: nodisx
created: 2026-12-04
found-by: Nodisx board (docs/COORDINATION.md, row "Nodisx | pxx | mkiso-tree.sh")
---

Nodisx asks that the ISO stop carrying every recipe's source tarball. Only
the tools' own sources go on the ISO; every other recipe fetches its
tarball on site (sha256 checked against sources.list, as now). This
shrinks the image and makes the on-site build fetch what it builds.

To settle first:
- which recipes are "the tools": the set needed to fetch at all (curl
  with mbedTLS, and what curl needs);
- where the fetch URLs live (sources.list holds names and sums only);
- what happens offline.
claude-dupwt takes it after the GPU recipes.
