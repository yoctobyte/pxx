#!/bin/sh
# simd.sh WORK [JOBS]: pixman 0.46.4 with SSE2 and SSSE3 on, built twice,
# once by gcc and once with pxx compiling every .c (tools/nodisx/gcc47/pxxcc.py),
# static, then pixman's own test suite in both. Prints both summaries and
# the tests whose result differs, and the seconds of the slow ones. pxx
# compiles with PXXGCC_OPT (default -O2), gcc with the release build's -O3.
# -t 40: correctness is what the run measures, not a time limit.
# feature-c-x86-simd-intrinsics-for-pixman
# Needs: gcc, ninja, python3 with venv (meson is installed into WORK), PXX.
set -e
WORK=$1
JOBS=${2:-4}
HERE=$(cd "$(dirname "$0")" && pwd)
PXX=${PXX:?set PXX to a pxx compiler}
V=0.46.4
SHA=d09c44ebc3bd5bee7021c79f922fe8fb2fb57f7320f55e97ff9914d2346a591c
mkdir -p "$WORK"
cd "$WORK"
[ -x venv/bin/meson ] || { python3 -m venv venv && venv/bin/pip -q install meson; }
MESON=$WORK/venv/bin/meson
[ -f pixman-$V.tar.gz ] || curl -sSfLO https://cairographics.org/releases/pixman-$V.tar.gz
echo "$SHA  pixman-$V.tar.gz" | sha256sum -c - >/dev/null
[ -d pixman-$V ] || tar -xzf pixman-$V.tar.gz
OPTS="-Ddefault_library=static -Dsse2=enabled -Dssse3=enabled -Dmmx=disabled -Dvmx=disabled
 -Darm-simd=disabled -Dneon=disabled -Da64-neon=disabled -Dmips-dspr2=disabled -Drvv=disabled
 -Dloongson-mmi=disabled -Dgtk=disabled -Dlibpng=disabled -Dopenmp=disabled -Dtests=enabled -Ddemos=disabled
 -Dtimers=false -Dbuildtype=release"
# gcc
[ -d gcc ] || CC=gcc $MESON setup gcc pixman-$V $OPTS >gcc-setup.log
ninja -C gcc -j "$JOBS" >gcc-build.log
# pxx: configure with gcc (meson's checks stay gcc's), then every compile
# in build.ninja goes through the wrapper
gcc -dM -E - </dev/null | sed 's/^#define \([A-Za-z0-9_]*\).*/#undef \1\n&/' > predefh.h
cat > pxx-cc <<EOF
#!/bin/sh
exec python3 $HERE/../gcc47/pxxcc.py cc "\$@"
EOF
chmod +x pxx-cc
if [ ! -d pxx ]; then
  CC=gcc $MESON setup pxx pixman-$V $OPTS >pxx-setup.log
  sed -i "s#^ command = gcc \(.* -c \$in\)\$# command = $WORK/pxx-cc \1#" pxx/build.ninja
  grep -c "pxx-cc" pxx/build.ninja
  # gcc's answers that pxx does not share (only test/utils uses them): GCC
  # vector extensions (utils-prng.c), __float128 (matrix-test.c) and
  # feenableexcept/FE_DIVBYZERO (utils.c). Gaps, recorded in the ticket.
  sed -i 's/^#define \(HAVE_GCC_VECTOR_EXTENSIONS\|HAVE_FLOAT128\|HAVE_FEENABLEEXCEPT\|HAVE_FEDIVBYZERO\)\b.*/\/* pxx: #undef \1 *\//' pxx/pixman/pixman-config.h
  grep -c "pxx: #undef" pxx/pixman/pixman-config.h
fi
mkdir -p pxxlog
: > pxxlog/fail.txt
PXXGCC_OPT=${PXXGCC_OPT--O2} PXX=$PXX PXXGCC_PREDEF=$WORK/predefh.h PXXGCC_LOG=$WORK/pxxlog PXXGCC_TOP=$WORK \
  ninja -C pxx -k 0 -j "$JOBS" >pxx-build.log 2>&1 || echo "pxx build: ninja failed, see pxx-build.log"
echo "pxx compile failures: $(wc -l < pxxlog/fail.txt)"
cut -f1,4 pxxlog/fail.txt | head -20
for b in gcc pxx; do
  (cd $b && $MESON test --no-rebuild -t 40 --print-errorlogs >../$b-test.log 2>&1) || true
  echo "== $b"; grep -E "^(Ok|Expected Fail|Fail|Unexpected Pass|Skipped|Timeout):" $b-test.log
done
for b in gcc pxx; do
  grep -E "^ *[0-9]+/[0-9]+ " $b-test.log | sed 's/^ *[0-9]*\/[0-9]* *//; s/ *[0-9.]*s *$//; s/ \+/ /g' | sort > $b-res.txt
done
echo "== differ (gcc | pxx)"
diff gcc-res.txt pxx-res.txt || true
echo "== seconds (gcc pxx), tests of 5 s and more"
for b in gcc pxx; do
  sed -n 's/^ *[0-9]*\/[0-9]* *\([^ ]*\) .* \([0-9.]*\)s *$/\1 \2/p' $b-test.log | sort >$b-time.txt
done
join gcc-time.txt pxx-time.txt | awk '$3 >= 5 || $2 >= 5'
