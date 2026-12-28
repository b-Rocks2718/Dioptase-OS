#!/bin/sh
# Regenerate Dioptase-OS/tests/overdrive2_guest.ok from the host player.
# Run whenever a physics rule, rival, traffic behaviour, or road changes.
set -eu
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
OS_ROOT="$(cd "$ROOT/../.." && pwd)"
PLAY="$ROOT/build/host/play"
OK="$OS_ROOT/tests/overdrive2_guest.ok"
BEATS="${1:-1500}"
RACE=3100                            # from the grid once round

make -C "$ROOT" build/host/play >/dev/null

TMP_DIR="$(mktemp -d)"
trap 'rm -rf "$TMP_DIR"' EXIT
SCRIPT="$TMP_DIR/check.txt"
cat > "$SCRIPT" <<EOF
check coast $BEATS
check city $BEATS
check harbour $BEATS
check flats $BEATS
check pass $BEATS
check tide $BEATS
check ring $BEATS
check gp_test $RACE
check gp_signal $RACE
EOF

"$PLAY" -root "$ROOT" -pics "$TMP_DIR" "$SCRIPT" | awk '/^overdrive2: / { print "*** " $0 }' > "$TMP_DIR/ok.tmp"
if [ "$(wc -l < "$TMP_DIR/ok.tmp")" -ne 9 ]; then
  echo "expect.sh: expected 7 region lines and 2 races from host player" >&2
  cat "$TMP_DIR/ok.tmp" >&2
  exit 1
fi
{
  cat "$TMP_DIR/ok.tmp"
  echo "*** overdrive2: assembly and C draw the same views"
  echo "***PASS overdrive2 guest"
} > "$OK"
cat "$OK"
