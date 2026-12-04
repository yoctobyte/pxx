#!/bin/sh
# cclog.sh: gcc, logging each compile as "cd DIR && gcc ARGS" for
# mkunits.py (record.sh). Use it as the Makefile's CC with CCLOG set:
#   make -C drivers/gpu CC=.../cclog.sh CCLOG=/abs/cc.log build/drmhost-virtio
q=
for a in "$@"; do q="$q '$(printf %s "$a" | sed "s/'/'\\\\''/g")'"; done
printf 'cd %s && gcc%s\n' "$(pwd)" "$q" >> "${CCLOG:?}"
exec gcc "$@"
