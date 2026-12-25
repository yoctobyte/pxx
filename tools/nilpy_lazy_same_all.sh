#!/bin/sh
# nilpy_lazy_same_all.sh JOBS STEP: tools/nilpy_lazy_same.py over every STEPth test program
ls test/test_nilpy_*.npy | awk "NR % $2 == 0" | xargs -P "$1" -n 4 python3 tools/nilpy_lazy_same.py compiler/pascal26
