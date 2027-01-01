---
summary: "GetStrProp/SetStrProp of a string[N] or ShortString property took the text in the object for a string handle: garbage, crash, overwritten fields"
type: bug
prio: 85
track: P
status: done
---
# A published short string property is read as an AnsiString

Field and accessor access both went through the AnsiString types. Now by the kind in the
property's type information, and a longer text is cut to N (fpc writes past the end of the
field). `GetTypeData(TypeInfo(ShortString))^.MaxLength` crashed: no data part. Added
`Get/SetWideStrProp` and `Get/SetUnicodeStrProp`.

In v458 and before. Fixed 2027-01-01. Test: `test/test_published_short_string_properties.pas` (compared with fpc).
