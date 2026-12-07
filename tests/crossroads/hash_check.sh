#!/bin/sh
# Compares Crossroads' broken SHA-1 with 1.14d's client's own, compiled from Source/D2BNClient/BnDownload.cpp:
# 600 random inputs of 0 to 255 bytes. Needs a C++17 compiler (c++); no game files.
set -e
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
S="$ROOT/Source/D2BNClient/BnDownload.cpp"
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
st=$(awk '/^struct D2BnetHashContextStrc$/ {f=1} f && /^};/ {print NR; exit}' "$S")
s0=$(grep -n '^struct D2BnetHashContextStrc$' "$S" | cut -d: -f1)
a=$(grep -n '^void __fastcall BNDOWNLOAD_HashTransform.*)$' "$S" | tail -1 | cut -d: -f1)
b=$(grep -n '^void __fastcall BNDOWNLOAD_HashBuffer.*)$' "$S" | tail -1 | cut -d: -f1)
e=$(awk -v s="$b" 'NR>s && /^}/ {print NR; exit}' "$S")
{
    echo '#include <cstring>'
    echo '#define __fastcall'
    grep -m1 '^#define HASH_ROL' "$S"
    sed -n "${s0},${st}p" "$S"
    sed -n "${a},$((b - 1))p" "$S"
    sed -n "${b},${e}p" "$S"
} > "$T/client_hash.cpp"
c++ -std=c++17 -w -I "$ROOT/engine/crossroads" -o "$T/hash_check" "$ROOT/tests/crossroads/hash_check.cpp" "$T/client_hash.cpp" "$ROOT/engine/crossroads/Crossroads.cpp"
"$T/hash_check"
