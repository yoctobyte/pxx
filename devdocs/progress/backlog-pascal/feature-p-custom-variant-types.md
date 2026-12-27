---
summary: "TCustomVariantType, TInvokeableVariantType and TPublishableVariantType are missing"
type: feature
prio: 30
track: P
---

FmtBCD needs them, and through it fcl-db (bufdataset, memds, dbase). The rest
of FmtBCD compiles up to line 865. dbase also needs FLock in BaseUnix.
