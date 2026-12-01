#!/bin/sh
# Run the host-side tests without touching the source tree.
# Requires Qt 6 (Core, Gui, Sql) and, for the barcode test, zxing-cpp.
set -eu

root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
build=$(mktemp -d -p /dev/shm harbour-catima-tests.XXXXXX)
trap 'rm -rf "$build"' EXIT

cd "$build"
qmake6 "$root/tests/tests.pro" >/dev/null
make -j"$(nproc)" >/dev/null
./logic_test

if [ -n "${ZXING_PREFIX:-}" ]; then
    mkdir barcode && cd barcode
    qmake6 "$root/tests/barcode_tests.pro" >/dev/null
    make -j"$(nproc)" >/dev/null
    ./barcode_test
else
    echo "ZXING_PREFIX is not set, skipping barcode tests"
fi
