#!/bin/bash
# check_gas_frontend.sh <compiler> <workprefix>
# The GNU as frontend (compiler/gasfront.inc), against GNU as itself:
#   1. test/gas_frontend.S (64-bit: cpp, macros, numeric labels, rip, PLT
#      calls into C, a .rodata table of code addresses, a symbol difference)
#      assembled by pxx and by gas, each linked by gcc with
#      test/gas_frontend_main.c: both programs print the expected text;
#   2. test/gas_frontend_code32.s: the 32-bit instruction text and every
#      relocation (type, symbol, addend) match gas's, after normalising the
#      encoding FORMS that print differently (moffs/SIB absolute, rel8/rel32);
#   3. refusals: a REX instruction and rip addressing under .code32.
set -u
PXX=$1; W=$2
fail() { echo "check_gas_frontend: FAIL: $*"; exit 1; }
command -v gcc > /dev/null || { echo "check_gas_frontend: SKIP (no gcc)"; exit 0; }

exp=$(cat test/gas_frontend.expected)
"$PXX" --emit-obj test/gas_frontend.S "$W"_p.o > "$W"_p.log 2>&1 || { cat "$W"_p.log; fail "pxx could not assemble test/gas_frontend.S"; }
gcc -c test/gas_frontend.S -o "$W"_g.o || fail "gas could not assemble test/gas_frontend.S"
for t in p g; do
  gcc -no-pie -o "$W"_$t test/gas_frontend_main.c "$W"_$t.o || fail "gcc could not link the $t object"
  got=$("$W"_$t) || fail "the $t program exited $?"
  [ "$got" = "$exp" ] || fail "the $t program printed:
$got"
done

norm() {
  objdump -dr -M i386,suffix "$1" | sed -n '/<entry32>:/,$p' |
    sed -E -e 's/^ *[0-9a-f]+:\t([0-9a-f]{2} )+ *\t/\t/' -e '/^ *[0-9a-f]+:\t([0-9a-f]{2} ?)+ *$/d' \
           -e 's/^\t\t\t[0-9a-f]+: /\t\t\t/' -e 's/\(,%eiz,1\)//' -e 's/ +[0-9a-f]+ <[^>]*>$//' \
           -e 's/^[0-9a-f]+ (<[^>]*>:)/\1/' -e 's/(R_X86_64_[A-Z0-9]+\t\.text)[+-]0x[0-9a-f]+/\1+(layout)/' \
           -e 's/[[:space:]]+$//' -e '/^$/d'
}
"$PXX" --emit-obj test/gas_frontend_code32.s "$W"_32p.o > "$W"_32p.log 2>&1 || { cat "$W"_32p.log; fail "pxx could not assemble test/gas_frontend_code32.s"; }
as test/gas_frontend_code32.s -o "$W"_32g.o || fail "gas could not assemble test/gas_frontend_code32.s"
norm "$W"_32p.o > "$W"_32p.txt
norm "$W"_32g.o > "$W"_32g.txt
[ "$(wc -l < "$W"_32g.txt)" -gt 30 ] || fail "the .code32 listing is too short to mean anything"
diff "$W"_32p.txt "$W"_32g.txt > "$W"_32.diff || { cat "$W"_32.diff; fail ".code32 instructions or relocations differ from gas"; }
# the data sections' relocations too (.multiboot, .data)
# (.rela.text is compared above, where code-local addends depend on encoding size)
rels() { readelf -rW "$1" | awk '/^Relocation section/ {s=$3} /R_X86_64/ && s != "'"'"'.rela.text'"'"'" {print s, $3, $5, $6, $7}'; }
diff <(rels "$W"_32p.o) <(rels "$W"_32g.o) || fail "relocations differ from gas"
cmp <(objcopy -O binary -j .multiboot "$W"_32p.o /dev/stdout) <(objcopy -O binary -j .multiboot "$W"_32g.o /dev/stdout) \
  || fail ".multiboot bytes differ from gas"

printf '\t.code32\n\tmovq %%rax, %%rbx\n' > "$W"_rex.s
out=$("$PXX" --emit-obj "$W"_rex.s "$W"_rex.o 2>&1) && fail "a REX instruction under .code32 was accepted"
echo "$out" | grep -q 'REX' || fail "the .code32 REX refusal does not say why: $out"
printf '\t.code32\n\tmovl x(%%rip), %%eax\n' > "$W"_rip.s
out=$("$PXX" --emit-obj "$W"_rip.s "$W"_rip.o 2>&1) && fail "rip addressing under .code32 was accepted"
echo "$out" | grep -q 'rip' || fail "the .code32 rip refusal does not say why: $out"
# 4. test/gas_frontend_code16.s: the .code16 region (up to t16b) must be
#    BYTE-IDENTICAL to gas's, with the same relocations; the .code16
#    branches (.text.br) must match as instruction text (gas relaxes them to
#    rel8, pxx keeps rel16). The .code32/.code64 tail is check 2's ground.
"$PXX" --emit-obj test/gas_frontend_code16.s "$W"_16p.o > "$W"_16p.log 2>&1 || { cat "$W"_16p.log; fail "pxx could not assemble test/gas_frontend_code16.s"; }
as test/gas_frontend_code16.s -o "$W"_16g.o || fail "gas could not assemble test/gas_frontend_code16.s"
symoff() { nm "$1" | awk -v s="$2" '$3 == s {print $1}'; }
n16=$(symoff "$W"_16g.o t16b)
[ -n "$n16" ] && [ "$n16" = "$(symoff "$W"_16p.o t16b)" ] || fail ".code16: t16b is at $(symoff "$W"_16p.o t16b) in pxx's object, $n16 in gas's"
n16=$((16#$n16))
[ "$n16" -gt 150 ] || fail "the .code16 region is too short to mean anything"
for t in p g; do objcopy -O binary -j .text "$W"_16$t.o "$W"_16$t.bin; head -c "$n16" "$W"_16$t.bin > "$W"_16$t.r16; done
cmp "$W"_16p.r16 "$W"_16g.r16 || {
  objdump -d -M i8086,suffix -j .text "$W"_16p.o | head -120 > "$W"_16p.lst
  objdump -d -M i8086,suffix -j .text "$W"_16g.o | head -120 > "$W"_16g.lst
  diff "$W"_16p.lst "$W"_16g.lst; fail ".code16 bytes differ from gas"; }
# offsets are 16 hex digits, so a string compare is a numeric one (mawk has no strtonum)
rel16() { readelf -rW "$1" | awk -v n="$(printf '%016x' "$n16")" '/R_X86_64/ && $1 < n {print $1, $3, $5, $6, $7}'; }
diff <(rel16 "$W"_16p.o) <(rel16 "$W"_16g.o) || fail ".code16 relocations differ from gas"
[ "$(rel16 "$W"_16g.o | wc -l)" -ge 2 ] || fail "the .code16 region has too few relocations to mean anything"
br16() { objdump -d -M i8086,suffix -j .text.br "$1" | sed -n '/^ *[0-9a-f]*:/p' | cut -f3 |
         sed -E -e 's/ +[0-9a-f]+ <.*>$//' -e 's/[[:space:]]+$//' -e 's/^jmpw$/jmp/'; }
diff <(br16 "$W"_16p.o) <(br16 "$W"_16g.o) || fail ".code16 branches differ from gas"
# 16-bit addressing under .code16 assembles (it was refused until
# feature-gas-code16-16-bit-addressing): `movw (%bx), %ax` is 8b 07.
printf '\t.code16\n\tmovw (%%bx), %%ax\n' > "$W"_bx.s
"$PXX" --emit-obj "$W"_bx.s "$W"_bx.o > "$W"_bx.log 2>&1 || { cat "$W"_bx.log; fail "16-bit addressing under .code16 was refused"; }
[ "$(objcopy -O binary -j .text "$W"_bx.o /dev/stdout | od -An -tx1 | tr -d ' \n')" = 8b07 ] || fail ".code16 movw (%bx), %ax is not 8b 07"
# 5. test/gas_frontend_x64_encodings.s: BYTE-IDENTICAL to gas, instruction by
#    instruction (NetBSD libc/libkern's shapes, and 64-bit immediates).
"$PXX" --emit-obj test/gas_frontend_x64_encodings.s "$W"_encp.o > "$W"_encp.log 2>&1 || { cat "$W"_encp.log; fail "pxx could not assemble test/gas_frontend_x64_encodings.s"; }
as test/gas_frontend_x64_encodings.s -o "$W"_encg.o || fail "gas could not assemble test/gas_frontend_x64_encodings.s"
objdump -d "$W"_encp.o | grep '^ ' | cut -f2- > "$W"_encp.txt
objdump -d "$W"_encg.o | grep '^ ' | cut -f2- > "$W"_encg.txt
[ "$(wc -l < "$W"_encg.txt)" -gt 40 ] || fail "the x64 encodings listing is too short to mean anything"
diff "$W"_encp.txt "$W"_encg.txt > "$W"_enc.diff || { cat "$W"_enc.diff; fail "x86-64 encodings differ from gas"; }
# 6. test/gas_frontend_extable.S: stac/clac and an __ex_table section of code
#    addresses (Rainyday 0024), byte-identical .text and the same relocations
"$PXX" --emit-obj test/gas_frontend_extable.S "$W"_exp.o > "$W"_exp.log 2>&1 || { cat "$W"_exp.log; fail "pxx could not assemble test/gas_frontend_extable.S"; }
gcc -c test/gas_frontend_extable.S -o "$W"_exg.o || fail "gas could not assemble test/gas_frontend_extable.S"
for t in p g; do objcopy -O binary -j .text "$W"_ex$t.o "$W"_ex$t.bin; done
cmp "$W"_exp.bin "$W"_exg.bin || fail "test/gas_frontend_extable.S: .text differs from gas"
exrel() { readelf -rW "$1" | sed -n '/__ex_table/,/^$/p' | awk '/R_X86_64/ {print $1, $3, $5, $6, $7}'; }
[ "$(exrel "$W"_exg.o | wc -l)" -eq 2 ] || fail "gas's __ex_table has not 2 relocations"
diff <(exrel "$W"_exp.o) <(exrel "$W"_exg.o) || fail "__ex_table relocations differ from gas"
readelf -SW "$W"_exp.o | grep -q ' __ex_table .* A ' || fail "__ex_table is not an allocated section"
# 7. test/gas_frontend_libffi_shapes.S: what libffi's x86 .S files need --
#    branch relaxation, `.org label + N` jump tables, movd/fldt/fstpt/movss/
#    movsd, call/jmp through memory, @unwind, forward equates, `X - .` data,
#    a self-named macro -- byte-identical .text and .eh_frame, the same
#    relocations; and the same under --shared-runtime, whose C header is not
#    forced into assembly. feature-gas-what-libffi-x86-assembly-needs
"$PXX" --emit-obj test/gas_frontend_libffi_shapes.S "$W"_ffp.o > "$W"_ffp.log 2>&1 || { cat "$W"_ffp.log; fail "pxx could not assemble test/gas_frontend_libffi_shapes.S"; }
"$PXX" --shared-runtime --emit-obj test/gas_frontend_libffi_shapes.S "$W"_ffs.o > "$W"_ffs.log 2>&1 || { cat "$W"_ffs.log; fail "pxx --shared-runtime could not assemble test/gas_frontend_libffi_shapes.S"; }
gcc -c test/gas_frontend_libffi_shapes.S -o "$W"_ffg.o 2>/dev/null || fail "gas could not assemble test/gas_frontend_libffi_shapes.S"
for t in p s g; do
  objcopy -O binary -j .text "$W"_ff$t.o "$W"_ff$t.text
  objcopy -O binary -j .eh_frame "$W"_ff$t.o "$W"_ff$t.eh
done
cmp "$W"_ffp.text "$W"_ffg.text || fail "test/gas_frontend_libffi_shapes.S: .text differs from gas"
cmp "$W"_ffp.eh "$W"_ffg.eh || fail "test/gas_frontend_libffi_shapes.S: .eh_frame differs from gas"
cmp "$W"_ffs.text "$W"_ffp.text || fail "test/gas_frontend_libffi_shapes.S: --shared-runtime changed .text"
ffrel() { readelf -rW "$1" | awk '/R_X86_64/ {print $1, $3, $5, $6, $7}' | sort; }
[ "$(ffrel "$W"_ffg.o | wc -l)" -eq 5 ] || fail "gas's libffi-shapes object has not 5 relocations"
diff <(ffrel "$W"_ffp.o) <(ffrel "$W"_ffg.o) || fail "test/gas_frontend_libffi_shapes.S: relocations differ from gas"
readelf -SW "$W"_ffp.o | grep -q ' .eh_frame *X86_64_UNWIND ' || fail ".eh_frame is not SHT_X86_64_UNWIND"
# 8. test/gas_i386_objects.S under --target=i386: an ELF32 EM_386 object,
#    .text and .data byte-identical to as --32, the same REL relocations
#    (calls to a global keep theirs, as gas's do). feature-gas-i386-objects
"$PXX" --target=i386 --emit-obj test/gas_i386_objects.S "$W"_i3p.o > "$W"_i3p.log 2>&1 || { cat "$W"_i3p.log; fail "pxx --target=i386 could not assemble test/gas_i386_objects.S"; }
as --32 test/gas_i386_objects.S -o "$W"_i3g.o || fail "as --32 could not assemble test/gas_i386_objects.S"
readelf -h "$W"_i3p.o | grep -q 'ELF32' && readelf -h "$W"_i3p.o | grep -q 'Intel 80386' || fail "the i386 object is not ELF32 EM_386"
for sec in .text .data; do
  for t in p g; do objcopy -O binary -j $sec "$W"_i3$t.o "$W"_i3$t$sec; done
  cmp "$W"_i3p$sec "$W"_i3g$sec || fail "test/gas_i386_objects.S: $sec differs from as --32"
done
i3rel() { readelf -rW "$1" | awk '/R_386/ {print $1, $3, $5}'; }
[ "$(i3rel "$W"_i3g.o | wc -l)" -ge 8 ] || fail "as --32's object has too few relocations to mean anything"
diff <(i3rel "$W"_i3p.o) <(i3rel "$W"_i3g.o) || fail "test/gas_i386_objects.S: relocations differ from as --32"
# 9. test/gas_nop_padding.S, as --64 and as --32: code alignment is gas's
#    nops (with its 0x90 after data), .p2align's MAX, .org's FILL.
#    feature-gas-nop-padding-as-gas
for m in 64 32; do
  if [ $m = 32 ]; then tg=--target=i386; else tg=; fi
  "$PXX" $tg --emit-obj test/gas_nop_padding.S "$W"_np${m}p.o > "$W"_np$m.log 2>&1 || { cat "$W"_np$m.log; fail "pxx could not assemble test/gas_nop_padding.S ($m)"; }
  as --$m test/gas_nop_padding.S -o "$W"_np${m}g.o || fail "as --$m could not assemble test/gas_nop_padding.S"
  for t in p g; do objcopy -O binary -j .text "$W"_np$m$t.o "$W"_np$m$t.bin; done
  cmp "$W"_np${m}p.bin "$W"_np${m}g.bin || fail "test/gas_nop_padding.S: .text differs from as --$m"
done
# 10. test/gas_label_difference_frags_and_xchg.S, as --64 and as --32:
#     a label difference is a constant only within one gas frag (the short
#     form; the long one across a branch, an alignment or an .org), and
#     register xchg as gas encodes it.
#     feature-gas-a-label-difference-across-a-frag-is-not-a-constant
for m in 64 32; do
  if [ $m = 32 ]; then tg=--target=i386; else tg=; fi
  "$PXX" $tg --emit-obj test/gas_label_difference_frags_and_xchg.S "$W"_fx${m}p.o > "$W"_fx$m.log 2>&1 || { cat "$W"_fx$m.log; fail "pxx could not assemble test/gas_label_difference_frags_and_xchg.S ($m)"; }
  as --$m test/gas_label_difference_frags_and_xchg.S -o "$W"_fx${m}g.o || fail "as --$m could not assemble test/gas_label_difference_frags_and_xchg.S"
  for t in p g; do objcopy -O binary -j .text "$W"_fx$m$t.o "$W"_fx$m$t.bin; done
  cmp "$W"_fx${m}p.bin "$W"_fx${m}g.bin || fail "test/gas_label_difference_frags_and_xchg.S: .text differs from as --$m"
done
echo "check_gas_frontend: OK"
