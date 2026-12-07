#!/bin/sh
# CrossroadsClient.cpp (docs/CROSSROADS.md, C5) under Wine against a crossroads server built for Linux.
#     tests/crossroads/client_test.sh LINUX_SERVER     (needs x86_64-w64-mingw32-g++ and wine)
set -e
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
SERVER=$1
T=$(mktemp -d)
PORT=$(python3 -c 'import socket; s=socket.socket(); s.bind(("127.0.0.1",0)); print(s.getsockname()[1])')
"$SERVER" --port "$PORT" --name "Test Server" --local > /dev/null &
SPID=$!
trap 'kill $SPID 2>/dev/null; rm -rf "$T"' EXIT
x86_64-w64-mingw32-g++-posix -std=c++17 -O1 -DPORT="\"$PORT\"" -o "$T/client_test.exe" "$ROOT/tests/crossroads/client_test.cpp" "$ROOT/engine/platform/CrossroadsClient.cpp" -lws2_32 -static
printf '# test\r\nTest Server\t127.0.0.1:%s\r\nDead\t127.0.0.1:1\r\nThird\texample.invalid\r\ncurrent 2\r\n' "$PORT" > "$T/Crossroads.txt"
cd "$T" && WINEDEBUG=-all wine ./client_test.exe
