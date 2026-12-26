#!/bin/sh
# genrec.sh: a generator the kernel build calls (flex, bison, bc, perl,
# python3, ...), recorded on the host and replayed on site, so the target
# needs none of them. Installed as a symlink named after the tool, in a
# directory ahead of PATH. GENREC_MODE=record runs the real tool (the next
# one on PATH) and stores what it made; GENREC_MODE=replay writes the
# stored result back and runs nothing.
#
# A call is keyed by the tool's name, its arguments and the sha256 of
# every argument that names an existing file (an input): the same command
# on the same inputs, in the same build layout, gets the same answer.
# GENREC_BASE is the build's top directory (linux-VERSION and obj in it):
# it is @W@ in the keys and in the recorded files, so the record on the
# host and the replay on the target, in different places, agree.
# GENREC_DIR holds one directory per key: `stdout`, and for each file the
# call wrote (an argument, or the value of a --opt=FILE / -oFILE
# argument, that was newer after the call), its path in `files` and its
# bytes in `f.N`. GENREC_DIR/calls lists every recorded call, readable.
# feature-nodisx-linux-recipe
set -eu
tool=$(basename "$0")
R=${GENREC_DIR:?GENREC_DIR not set}
mode=${GENREC_MODE:?GENREC_MODE not set (record or replay)}

# the candidate file names among the arguments
cands() {
    for a in "$@"; do
        case $a in
        --*=*) printf '%s\n' "${a#*=}" ;;
        -o?*) printf '%s\n' "${a#-o}" ;;
        -*) ;;
        *) printf '%s\n' "$a" ;;
        esac
    done
}

base=${GENREC_BASE:?GENREC_BASE not set}

# the base directory, as @W@
norm() {
    x=$1
    while :; do
        case $x in
        *"$base"*) x="${x%%"$base"*}@W@${x#*"$base"}" ;;
        *) break ;;
        esac
    done
    printf '%s\n' "$x"
}

keyof() {
    {
        printf '%s\n' "$tool"
        for a in "$@"; do printf 'arg %s\n' "$(norm "$a")"; done
        cands "$@" | while IFS= read -r c; do
            [ -f "$c" ] && printf 'in %s %s\n' "$(norm "$c")" "$(sha256sum < "$c" | cut -c1-64)"
        done
    } | sha256sum | cut -c1-64
}

if [ "$mode" = replay ]; then
    k=$(keyof "$@")
    d=$R/$k
    if [ ! -d "$d" ]; then
        echo "genrec: $tool $*: not recorded on the build host (key $k)" >&2
        exit 1
    fi
    n=0
    if [ -f "$d/files" ]; then
        while IFS= read -r p; do
            p=$(printf '%s\n' "$p" | sed "s|@W@|$base|g")
            mkdir -p "$(dirname "$p")"
            sed "s|@W@|$base|g" "$d/f.$n" > "$p"
            n=$((n + 1))
        done < "$d/files"
    fi
    sed "s|@W@|$base|g" "$d/stdout"
    exit 0
fi

# record: the real tool is the next one of that name on PATH
self=$(cd "$(dirname "$0")" && pwd -P)
real=
IFS_=$IFS; IFS=:
for p in $PATH; do
    [ -n "$p" ] || continue
    q=$(cd "$p" 2>/dev/null && pwd -P) || continue
    [ "$q" = "$self" ] && continue
    if [ -x "$p/$tool" ]; then real=$p/$tool; break; fi
done
IFS=$IFS_
[ -n "$real" ] || { echo "genrec: no real $tool on PATH" >&2; exit 127; }
k=$(keyof "$@")
d=$R/$k
mkdir -p "$R"
t=$R/.tmp.$$
mkdir -p "$t"
: > "$t/stamp"
sleep 1
rc=0
"$real" "$@" > "$t/stdout" || rc=$?
if [ $rc -ne 0 ]; then cat "$t/stdout"; rm -rf "$t"; exit $rc; fi
n=0
: > "$t/files"
cands "$@" | while IFS= read -r c; do
    if [ -f "$c" ] && [ "$c" -nt "$t/stamp" ]; then
        sed "s|$base|@W@|g" "$c" > "$t/f.$n"
        norm "$c" >> "$t/files"
        n=$((n + 1))
    fi
done
rm -rf "$d"
mv "$t" "$d"
rm -f "$d/stamp"
printf '%s %s %s\n' "$k" "$tool" "$*" >> "$R/calls"
sed "s|$base|@W@|g" "$d/stdout" > "$d/stdout.n" && mv "$d/stdout.n" "$d/stdout"
sed "s|@W@|$base|g" "$d/stdout"
