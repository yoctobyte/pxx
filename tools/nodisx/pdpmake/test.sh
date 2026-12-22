#!/bin/sh
# test.sh WORKDIR: pdpmake's own testsuite (testsuite/runtest) against the
# on-site build and against record.sh's gcc build; the summaries must match.
# A Nodisx session's hand build gave 64 PASS, 1 SKIPPED, 0 FAIL for both.
#
#   NODISX_WORK=/data/tmp/nodisx tools/nodisx/pdpmake/test.sh /data/tmp/nodisx/pdpmake-onsite
set -eu
W=${NODISX_WORK:?set NODISX_WORK to a work directory}
ON=${1:?usage: test.sh ONSITE-WORKDIR}
run() {   # run BINARY -> the testsuite's summary lines
  d=$(mktemp -d)
  cp -R "$W/pdpmake-ref/testsuite" "$d/testsuite"
  cp "$1" "$d/make"
  (cd "$d/testsuite" && ./runtest 2>&1) | grep -E '^(PASS|FAIL|SKIP)' | sort > "$d.out"
  awk '{ n[$1]++ } END { for (k in n) print k, n[k] }' "$d.out" | sort
  grep '^FAIL' "$d.out" || true
  rm -rf "$d" "$d.out"
}
a=$(run "$ON/pdpmake")
b=$(run "$W/pdpmake-ref/make")
echo "pxx: $a"
echo "gcc: $b"
[ "$a" = "$b" ] && echo "pdpmake test: SAME" || { echo "pdpmake test: DIFFERENT"; exit 1; }
