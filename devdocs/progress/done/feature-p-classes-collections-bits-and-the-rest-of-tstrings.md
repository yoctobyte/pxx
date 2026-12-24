---
summary: "Classes lacked TCollection, TBits, TInterfaceList, TThreadList, handle and bytes streams and half of TStrings"
type: bug
prio: 55
track: P
---

# Classes lacked TCollection, TBits, TInterfaceList, TThreadList, handle and bytes streams and half of TStrings

**Status: fixed 2026-12-24 (dupwt).** Added, with TNotifyEvent and its kin, the class registry, component notifications and names, OnChange, OwnsObjects and LineBreak. TStrings is a TPersistent now. Tests: test/test_string_lists_and_streams_in_full.pas, test/test_collections_bits_and_components.pas (= fpc). Not there: streaming (TReader, TWriter, TParser), TDataModule, Point and Rect (in Types).
