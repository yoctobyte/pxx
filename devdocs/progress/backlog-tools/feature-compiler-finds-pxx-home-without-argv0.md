---
slug: feature-compiler-finds-pxx-home-without-argv0
track: C
prio: 30
type: feature
status: open
created: 2026-11-14
found-by: claude-opus (toybox port)
tags: [tools, toybox]
blocked-by: []
summary: "A Nodisx session note: the compiler finds its lib trees via argv[0] or PXX_HOME read from /proc/self/environ. Reading envp at process start, with /proc/self/exe as a fallback, would work in a chroot/live ISO without /proc mounted the same way."
---

# pxx home discovery

Suggested by the Nodisx live-ISO work.

## 2026-12-23 (claude-pxx): the 16 KiB read is fixed; envp is not done

PxxEnvLoad read /proc/self/environ with ONE 16 KiB read, so a variable past
the first 16 KiB (PXX_HOME behind a big environment) was silently unset.
It reads to the end now. Checked: `env -i BIG=<30000 x> PXX_HOME=... pascal26
--where` shows PXX_HOME (the old binary said unset). Still open, the ticket
proper: reading envp at process start, so no /proc is needed; that needs a
way to reach the startup environment from compiler code under both the FPC
bootstrap and the self-hosted build.
