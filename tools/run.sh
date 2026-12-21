#!/usr/bin/env bash
# run.sh -- start DeOSmsx in openMSX with build/disk as drive A (make disk).
#
#   tools/run.sh                 interactive: Philips NMS 8250 + Nextor (Sunrise IDE)
#                                + 512 KB memory mapper, mouse in port 1
#   tools/run.sh --128k          without the 512 KB (no room for applications)
#   tools/run.sh --shot N FILE   headless: types DEOS, waits N seconds of MSX
#                                time, saves a screenshot in FILE and quits
#
# MACHINE=... picks another MSX2 machine of openMSX. Needs, in
# ~/.openmsx/share/systemroms: the ROMs of that machine and
# Nextor-2.1.1.SunriseIDE.ROM (https://github.com/Konamiman/Nextor/releases).
set -eu
cd "$(dirname "$0")/.."
MACHINE=${MACHINE:-Philips_NMS_8250}
EXTS=(-ext SunriseIDE_Nextor -ext ram512k)
SHOT=""
while [ $# -gt 0 ]; do
  case $1 in
    --128k) EXTS=(-ext SunriseIDE_Nextor);;
    --shot) SECS=$2; SHOT=$(cd "$(dirname "$3")" && pwd)/$(basename "$3"); shift 2;;
    *) echo "unknown option $1"; exit 1;;
  esac
  shift
done
[ -f build/disk/DEOS.COM ] || { echo "run 'make disk' first"; exit 1; }

T=$(mktemp -t deosrun).tcl
if [ -n "$SHOT" ]; then
  cat > "$T" <<EOF
after time 30 { type "deos\\r" }
after time $((30 + SECS)) { screenshot -raw "$SHOT"; exit }
EOF
  timeout $((SECS + 120)) openmsx -machine "$MACHINE" "${EXTS[@]}" -diska build/disk -script "$T" \
      2>&1 | grep -v '^$' || true
else
  cat > "$T" <<'EOF'
plug joyporta mouse
EOF
  exec openmsx -machine "$MACHINE" "${EXTS[@]}" -diska build/disk -script "$T"
fi
