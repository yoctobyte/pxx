---
summary: "GetOrdProp and SetOrdProp on a property with a virtual getter or setter ran the method of the class that declares the property; one with an index got no index; SetOrdProp of a read-only property wrote over the VMT pointer"
type: bug
prio: 70
track: P
---

# GetOrdProp and SetOrdProp on a property with a virtual getter or setter ran the method of the class that declares the property; one with an index got no index; SetOrdProp of a read-only property wrote over the VMT pointer

**Status: fixed 2026-12-25 (dupwt).** TPropInfo gives the VMT offset of a virtual accessor (PropProcs, as fpc), and typinfo passes the index. fpc raises EPropertyError for a read-only property; here nothing happens, since typinfo does not use SysUtils.
