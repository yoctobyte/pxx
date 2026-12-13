# bug: D* to B* and D* to cv void* were ambiguous

`os << ss.rdbuf()` (a `stringbuf*`) was ambiguous between
`operator<<(streambuf*)` and `operator<<(const void*)`, 5 cmake units
(cmExportAndroidMKGenerator, cmExportCMakeConfigGenerator, cmQtAutoGen,
cmXMLParser, cmXMLWriter).

Cause: the X* to void* conversion recorded `BaseFrom = -2`, so the
[over.ics.rank]/4.4 comparison, which needs the same source class on both
sides, never compared it with a D* to B* conversion. Now a class pointee
records its class as BaseFrom; BaseTo stays -2 (worst).

Test: cpp17/derived_pointer_prefers_base_over_void_pointer.
