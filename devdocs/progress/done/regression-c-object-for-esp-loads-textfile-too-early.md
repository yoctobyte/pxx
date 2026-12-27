---
summary: "--emit-obj of any C file for ESP failed inside textfile.pas; uses unix did not compile with the pin"
type: bug
prio: 80
track: P
---

Since 5b9dbc4fac a unit that names MkDir, RmDir, ChDir or GetDir loads textfile.
The ESP backend declares libc's `mkdir` and `rmdir`, so textfile was loaded from
inside the platform units it is built on. A unit with its own routine of the name
no longer asks for textfile.

`uses unix` used PPChar as a cast, which the pinned compiler does not know.
lib_floattostr expected 3E-5; fpc 3.2.2 and pxx give 0.00003.

Tests: c_reaches_crtl_on_the_esp_idf_profile, c_string_literal_to_an_external_on_esp,
c_variadic_on_windowed_xtensa, lib_unixshims, lib_synapse, lib_floattostr.
Found by seven's 59th run.
