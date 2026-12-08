#!/bin/bash
# The security fixes' cases (docs/SECURITY.md): each file in tools/fuzz/cases/ is a run of packets that stops 1.14d's
# server. Each must stop the server with --stock and be handled with the fixes on.
#
#     tools/fuzz/check_fixes.sh FUZZ_SERVER GAMEDIR
set -u
FUZZ=$1
GAMEDIR=$(cd "$2" && pwd)
HERE=$(cd "$(dirname "$0")" && pwd)
w() { echo "Z:$(echo "$1" | tr / '\\')"; }
MPQS=()
for m in d2data.mpq d2exp.mpq d2sfx.mpq Patch_D2.mpq; do MPQS+=(--mpq "$(w "$GAMEDIR/$m")"); done
cd "$GAMEDIR"
fail=0
for c in "$HERE"/cases/*.txt; do
  stock=$("$FUZZ" "${MPQS[@]}" --replay "$c" --stock --log /tmp/fuzz_check.txt 2>&1 | grep -c '^fuzz: done')
  fixed=$("$FUZZ" "${MPQS[@]}" --replay "$c" --log /tmp/fuzz_check.txt 2>&1 | grep -c '^fuzz: done')
  if [ "$stock" = 0 ] && [ "$fixed" = 1 ]; then r=ok; else r=FAILED; fail=1; fi
  printf "%-24s stock: %-8s fixes: %-8s %s\n" "$(basename "$c" .txt)" "$([ "$stock" = 0 ] && echo stops || echo runs)" "$([ "$fixed" = 1 ] && echo runs || echo stops)" "$r"
done
exit $fail
