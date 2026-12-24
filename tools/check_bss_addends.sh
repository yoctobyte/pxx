#!/bin/sh
# check_bss_addends.sh OBJ: every relocation against the .bss section symbol
# must land inside this object's .bss. A dropped .bss hole (an extern's slot)
# shrinks the section; a reference that is not remapped past it points into
# the NEXT object's .bss once linked (Rainyday aarch64: vm.c's early_used in
# timer.c's data, the serial console lost after two lines).
obj=$1
sz=$(readelf -SW "$obj" | awk '$2 == ".bss" || $3 == ".bss" { for (i = 1; i <= NF; i++) if ($i == "NOBITS") { print $(i + 3); exit } }')
[ -n "$sz" ] || { echo "check_bss_addends: $obj has no .bss"; exit 1; }
max=-1
for h in $(readelf -rW "$obj" | grep -o '\.bss + [0-9a-f]*' | awk '{ print $3 }'); do
  v=$(printf '%d' "0x$h"); [ "$v" -gt "$max" ] && max=$v
done
[ "$max" -ge 0 ] || { echo "check_bss_addends: $obj has no .bss relocation"; exit 1; }
if [ "$max" -lt "$(printf '%d' "0x$sz")" ]; then echo "bss addends inside ($max < $((0x$sz)))"
else echo "check_bss_addends: FAIL $obj: .bss + $max is past its .bss ($((0x$sz)) bytes)"; exit 1; fi
