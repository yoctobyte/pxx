#!/usr/bin/env bash
# SPDX-License-Identifier: MPL-2.0
#
# aio_tls_devtest.sh -- TLS clients of NilPy programs: ssl.MemoryBIO and
# SSLObject, asyncio's ssl= and start_tls, key updates, servers that want another
# key exchange or a cookie (HelloRetryRequest), and contexts in several threads.
# Against `openssl s_server` and an asyncio server under CPython. Every
# program runs under CPython as well, and its output has to be the same.
# Opt-in like the other TLS devtests (`make aio-tls-devtest`); skips without the
# openssl CLI or python3. What it makes in /tmp (certificates for a day,
# programs) stays for the system to clear.
set -u
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
PXX=${PXX:-"$ROOT/compiler/pascal26"}
D=$(mktemp -d /tmp/pxx_aiotls.XXXXXX)
PIDS=""
fail=0
say() { printf '%s\n' "$*"; }
cleanup() { for p in $PIDS; do kill "$p" 2>/dev/null; done; }
trap cleanup EXIT INT TERM

say "=== aio-tls-devtest ==="
command -v openssl >/dev/null 2>&1 || { say "SKIP: no openssl CLI"; exit 0; }
python3 -c 'import ssl, sys; sys.exit(sys.version_info < (3, 12))' 2>/dev/null || {
  say "SKIP: no python3 >= 3.12 with ssl"; exit 0; }

printf 'subjectAltName=DNS:localhost\n' > "$D/ext"
mint() {   # $1 = name
  openssl req -x509 -newkey ec -pkeyopt ec_paramgen_curve:P-256 -keyout "$D/$1.cakey" -out "$D/$1.ca" -days 1 \
    -nodes -subj "/CN=PXX CA $1" -addext "keyUsage=critical,keyCertSign,cRLSign" >/dev/null 2>&1 &&
  openssl req -newkey ec -pkeyopt ec_paramgen_curve:P-256 -keyout "$D/$1.key" -out "$D/$1.csr" -nodes \
    -subj "/CN=localhost" >/dev/null 2>&1 &&
  openssl x509 -req -in "$D/$1.csr" -CA "$D/$1.ca" -CAkey "$D/$1.cakey" -CAcreateserial -days 1 \
    -extfile "$D/ext" -out "$D/$1.leaf" >/dev/null 2>&1
}
mint good && mint other || { say "INCONCLUSIVE: openssl could not mint the chain"; exit 2; }

WEB=$((20000 + RANDOM % 10000)); PY=$((WEB + 10000))
openssl s_server -accept $WEB -cert "$D/good.leaf" -key "$D/good.key" -tls1_3 -www -quiet >/dev/null 2>&1 </dev/null &
PIDS="$PIDS $!"
python3 "$ROOT/tools/aio_tls_server.py" $PY "$D/good.leaf" "$D/good.key" > "$D/server" 2>/dev/null </dev/null &
PIDS="$PIDS $!"
i=0; while [ $i -lt 100 ]; do
  grep -q up "$D/server" &&
    openssl s_client -connect "127.0.0.1:$WEB" -tls1_3 </dev/null >/dev/null 2>&1 && break
  i=$((i+1)); sleep 0.1
done

build() {   # $1 = program
  "$PXX" --threadsafe "$ROOT/test/$1.npy" "$D/$1" >"$D/build.log" 2>&1 && return 0
  say "FAIL  $1: build"; tail -3 "$D/build.log"; fail=1; return 1
}
row() {     # $1 = what, $2 = program, then its arguments
  what=$1; prog=$2; shift 2
  timeout 120 python3 -W ignore "$ROOT/test/$prog.npy" "$@" > "$D/want" 2>&1
  timeout 120 "$D/$prog" "$@" > "$D/got" 2>&1
  if diff "$D/got" "$D/want" > "$D/diff"; then say "OK    $what"
  else say "FAIL  $what"; sed 's/^/      /' "$D/diff" | head -20; fail=1; fi
}
build lib_tls_memory_bio && for step in 1 7 1000 70000; do
  row "MemoryBIO, $step bytes at a time" lib_tls_memory_bio localhost $WEB "$D/good.ca" $step
done
# servers that answer the first hello with a HelloRetryRequest
i=2
for how in "-groups P-256" "-stateless -groups X25519" "-stateless -groups P-256"; do
  HRR=$((WEB + i)); i=$((i+1))
  openssl s_server -accept $HRR -cert "$D/good.leaf" -key "$D/good.key" -tls1_3 -www -quiet $how >/dev/null 2>&1 </dev/null &
  PIDS="$PIDS $!"
  sleep 1
  for step in 1 70000; do
    row "s_server $how, $step bytes at a time" lib_tls_memory_bio localhost $HRR "$D/good.ca" $step
  done
done
# a context that trusts nothing must not fall back on this one
export SSL_CERT_FILE="$D/good.ca"
build lib_tls_threads && row "contexts of several threads" lib_tls_threads $WEB "$D/good.ca" "$D/other.ca"
build lib_aio_tls_client && row "open_connection(ssl=)" lib_aio_tls_client $WEB "$D/good.ca" "$D/other.ca"
build lib_aio_tls_streams && row "streams, protocols, start_tls" lib_aio_tls_streams $PY "$D/good.ca"

if build lib_aio_tls_key_update; then
  KU=$((WEB + 1))
  (sleep 2; echo one; sleep 1; echo K; sleep 1; echo two; sleep 1; echo k; sleep 1; echo three; sleep 2; echo Q) |
    timeout 60 openssl s_server -accept $KU -cert "$D/good.leaf" -key "$D/good.key" -tls1_3 > "$D/ku" 2>&1 &
  sleep 1
  timeout 60 "$D/lib_aio_tls_key_update" $KU "$D/good.ca" > "$D/got" 2>&1
  printf "b'one\\\\n'\nb'two\\\\n'\nb'three\\\\n'\nb''\n" > "$D/want"
  if diff "$D/got" "$D/want" > "$D/diff" && [ "$(grep -ac '^answer' "$D/ku")" = 3 ]; then say "OK    key updates"
  else say "FAIL  key updates"; sed 's/^/      /' "$D/diff"; fail=1; fi
fi

if [ $fail -ne 0 ]; then say "aio-tls-devtest: RED"; exit 1; fi
say "aio-tls-devtest: GREEN"
