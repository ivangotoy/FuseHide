#!/bin/sh
# Host unit tests for the native policy code (no NDK, no device): sh app/src/test/cpp/run.sh
# Builds every *_test.cpp here with the policy sources and runs them. Not part of the APK or zip.
# _GLIBCXX_ASSERTIONS turns a read of an empty optional into an abort instead of garbage.
set -u
HERE="$(cd "$(dirname "$0")" && pwd)"
SRC="$HERE/../../main/cpp"
CXX="${CXX:-c++}"
command -v "$CXX" >/dev/null 2>&1 || { echo "FAIL no C++ compiler ($CXX)"; exit 1; }
OUT="$(mktemp -d)" || exit 1
trap 'rm -rf "$OUT"' EXIT
"$CXX" -std=c++20 -O1 -g -Wall -D_GLIBCXX_ASSERTIONS -I"$SRC" -I"$HERE/stubs" -I"$HERE/support" \
    "$HERE"/*_test.cpp "$HERE/support/test_main.cpp" "$HERE/support/runtime_stubs.cpp" \
    "$SRC/fusehide/policy/path_policy.cpp" "$SRC/fusehide/policy/unicode_policy.cpp" \
    "$SRC/fusehide/core/root_snapshot_cache.cpp" \
    -o "$OUT/hosttests" || { echo "FAIL host test build"; exit 1; }
"$OUT/hosttests"
