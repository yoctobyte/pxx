---
summary: "v[1] := F, v an array of arrays of Currency and F giving one, stored garbage"
type: bug
prio: 75
track: P
status: done
---
# A row of Currency from a function is garbage

The rounding of a store to a Currency was applied to the array's address. Only a row of a
larger array was affected; a plain `c := F` was right. In v458 and before. Found by random
programs compared with fpc, 2027-01-01. Tests: `test_rows_of_currency`,
`test_currency_rows_from_functions`.

Found with it: `list.add(list[0])`, the default property giving a dynamic array of anything but
Integer, was refused (`test_a_generic_list_of_arrays_takes_its_own_elements`).
