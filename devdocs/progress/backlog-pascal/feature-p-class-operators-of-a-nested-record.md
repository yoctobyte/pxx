---
summary: "Pascal: `class operator TOuter.TInner.Add(...)` is refused (`expected operator symbol after operator keyword`); fpc takes it"
type: feature
prio: 25
track: P
status: open
---
# Class operators of a record nested in a class

ParseOperatorDef takes one `TRec.` before the operator. A record declared inside a class needs the whole path, and its
name in the signature looked up in the outer class. A top-level `operator +` over the nested type works. Loud.
