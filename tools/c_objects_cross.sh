#!/bin/bash
# c_objects_cross.sh COMPILER OUTDIR: test/c_objects_{struct_abi,initialised_globals,variadics}_{a,b}.c
# compiled apart and linked, on arm32, riscv32 and aarch64, against the .expected
# file (gcc's output). The two objects are also mixed with clang's: the structs on
# aarch64 only, since they do not travel as the platform's ABI says elsewhere. Needs clang and ld.lld for the
# start code and the link; without them it says so and passes.
# bug-c-a-struct-result-between-pxx-objects-on-arm32-and-riscv32
# bug-c-a-union-of-floats-on-aarch64-is-not-an-hfa
# bug-c-riscv32-variadic-calls-leave-sp-unaligned-for-a-gcc-callee
# bug-c-an-esp-riscv32-or-arm32-object-never-runs-its-initialisers
C=$1; T=$2/cobjx
command -v clang > /dev/null && command -v ld.lld > /dev/null || { echo "c_objects_cross: no clang/ld.lld, NOT run"; exit 0; }
mkdir -p "$T"
# program entry: run the constructors, then main, then exit
cat > "$T/go.c" <<'X'
typedef void (*F)(int, char **, char **);
extern F __init_array_start[], __init_array_end[];
extern int main(int, char **, char **);
extern void st_exit(int);
void st_go(int c, char **v, char **e) { F *p; for (p = __init_array_start; p != __init_array_end; p++) (*p)(c, v, e); st_exit(main(c, v, e)); }
X
cat > "$T/aarch64.s" <<'X'
.globl _start, st_exit
st_exit: mov x8, #94
 svc #0
_start: mov x29, #0
 ldr x0, [sp]
 add x1, sp, #8
 add x2, x1, x0, lsl #3
 add x2, x2, #8
 bl st_go
X
cat > "$T/arm32.s" <<'X'
.syntax unified
.arm
.globl _start, st_exit
st_exit: mov r7, #248
 svc #0
_start: mov r11, #0
 ldr r0, [sp]
 add r1, sp, #4
 add r2, r1, r0, lsl #2
 add r2, r2, #4
 bl st_go
X
cat > "$T/riscv32.s" <<'X'
.globl _start, st_exit
st_exit: li a7, 94
 ecall
_start: lw a0, 0(sp)
 addi a1, sp, 4
 slli a2, a0, 2
 add a2, a2, a1
 addi a2, a2, 4
 andi sp, sp, -16
 call st_go
X
one() { # TARGET A B LABEL
  ld.lld --allow-multiple-definition "$T/$1.st.o" "$T/$1.go.o" "$T/$1.$2.o" "$T/$1.$3.o" -o "$T/$1.exe" || { echo "$1 $4: link failed"; exit 1; }
  tools/expect_same.sh "$1 $N $4" "$(tools/run_target.sh "$1" "$T/$1.exe" 2>&1)" "$(cat $N.expected)" || exit 1
}
for t in arm32 riscv32 aarch64; do
  p=
  case $t in
    arm32) cl="--target=armv7-linux-gnueabi -mfloat-abi=softfp";;
    riscv32) cl="--target=riscv32-linux-gnu -march=rv32imafdc -mabi=ilp32"; p=--platform=posix;;
    aarch64) cl="--target=aarch64-linux-gnu";;
  esac
  clang $cl -c "$T/$t.s" -o "$T/$t.st.o" && clang $cl -ffreestanding -O1 -c "$T/go.c" -o "$T/$t.go.o" || { echo "c_objects_cross: clang has no $t, NOT run"; continue; }
  for N in test/c_objects_struct_abi test/c_objects_initialised_globals test/c_objects_variadics; do for o in -O0 -O2; do
    for u in a b; do "$C" --target=$t $p $o --emit-obj ${N}_$u.c "$T/$t.p$u.o" > /dev/null || exit 1; done
    one $t pa pb "$o pxx+pxx"
    if [ $t = aarch64 ] || [ $N = test/c_objects_variadics ]; then
      for u in a b; do clang $cl -w -ffreestanding -O1 -c ${N}_$u.c -o "$T/$t.c$u.o" || exit 1; done
      one $t pa cb "$o pxx caller, clang callee"
      # its callee object brings no printf for clang's half
      [ $N = test/c_objects_initialised_globals ] || one $t ca pb "$o clang caller, pxx callee"
    fi
  done; done
done
