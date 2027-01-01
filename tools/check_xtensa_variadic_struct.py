#!/usr/bin/env python3
"""Variadic C functions that return a struct by value, windowed xtensa.

test/c_variadic_struct_results.c as --emit-obj, linked `ld -e app_main`, must
print what gcc prints. Exits 0, saying so, without qemu-xtensa or the xtensa
binutils.
usage: tools/check_xtensa_variadic_struct.py <compiler> <tmpdir>
feature-a-variadic-c-functions-on-the-windowed-xtensa-abi
"""
import glob
import os
import shutil
import subprocess
import sys

SRC = 'test/c_variadic_struct_results.c'
FLAGS = ['--target=xtensa', '--platform=posix', '--xtensa-soft-mulhigh',
         '--xtensa-abi=windowed', '--no-ro-data', '--emit-obj']


def main():
    cc, tmp = sys.argv[1], sys.argv[2]
    obj, elf = os.path.join(tmp, 'c_xt_vasr.o'), os.path.join(tmp, 'c_xt_vasr.elf')
    subprocess.run([cc] + FLAGS + [SRC, obj], check=True, stdout=subprocess.DEVNULL)
    qemu = shutil.which('qemu-xtensa')
    bins = sorted(glob.glob(os.path.expanduser(
        '~/.espressif/tools/xtensa-esp-elf/*/xtensa-esp-elf/bin/xtensa-esp32s3-elf-ld')))
    if not qemu or not bins:
        print('check_xtensa_variadic_struct: no qemu-xtensa or xtensa binutils, NOT run')
        return 0
    subprocess.run([bins[-1], '-e', 'app_main', '-Ttext=0x10000', obj, '-o', elf], check=True)
    out = subprocess.run([qemu, elf], capture_output=True, text=True, timeout=60).stdout
    if out != open('test/c_variadic_struct_results.expected').read():
        print('check_xtensa_variadic_struct: FAIL, said %r' % out)
        return 1
    print('check_xtensa_variadic_struct: OK')
    return 0


if __name__ == '__main__':
    sys.exit(main())
