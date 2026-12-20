#!/usr/bin/env bash
# Pull the latest code, build the freddy firmware, and install it over WiFi
# (the same /update endpoint as Settings > Firmware update on the page).
#
#   tools/deploy-freddy.sh                  # pull, build, upload to freddy.local
#   tools/deploy-freddy.sh -H 192.168.86.54 # use an IP instead of the .local name
#   tools/deploy-freddy.sh -n               # don't git pull (build what's checked out)
#   tools/deploy-freddy.sh -b               # build only, no upload
#
# The PIN comes from $FREDDY_PIN, or it asks. The host can also be set with $FREDDY_HOST.
# Needs: git, curl, and arduino-cli with the esp32 core and the sketch's libraries
# (arduino-cli shares ~/.arduino15 and ~/Arduino/libraries with the Arduino IDE,
# so whatever the IDE has installed is already there).
set -euo pipefail

HOST="${FREDDY_HOST:-freddy.local}"
PULL=1
UPLOAD=1
FQBN="esp32:esp32:esp32s3:CDCOnBoot=cdc,FlashSize=16M,PSRAM=opi,PartitionScheme=custom"

while getopts "H:nbh" opt; do
  case "$opt" in
    H) HOST="$OPTARG" ;;
    n) PULL=0 ;;
    b) UPLOAD=0 ;;
    *) sed -n '2,13p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
  esac
done

REPO="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
SKETCH="$REPO/firmware/freddy"
BUILD="${TMPDIR:-/tmp}/freddy-build"
CLI="${ARDUINO_CLI:-arduino-cli}"

die() { echo "error: $*" >&2; exit 1; }

command -v "$CLI" >/dev/null || die "arduino-cli not found. Install it (https://arduino.github.io/arduino-cli/latest/installation/) or set ARDUINO_CLI=/path/to/arduino-cli"
command -v curl >/dev/null || die "curl not found"

# Without secrets.h the firmware starts its own access point instead of joining your WiFi,
# and you'd lose it from the network after the update.
[[ -f "$SKETCH/secrets.h" ]] || die "firmware/freddy/secrets.h is missing (copy secrets.h.example and fill in your WiFi). Not building."

if (( PULL )); then
  echo "==> git pull"
  git -C "$REPO" pull --ff-only
fi

VERSION="$(sed -n 's/^#define FW_VERSION "\(.*\)"/\1/p' "$SKETCH/config.h")"
echo "==> building freddy v$VERSION"
"$CLI" compile --fqbn "$FQBN" --build-path "$BUILD" "$SKETCH"
BIN="$BUILD/freddy.ino.bin"
[[ -f "$BIN" ]] || die "build finished but $BIN wasn't made"

(( UPLOAD )) || { echo "==> built $BIN (not uploading)"; exit 0; }

PIN="${FREDDY_PIN:-}"
if [[ -z "$PIN" ]]; then
  read -rsp "Freddy's PIN: " PIN; echo
fi

echo "==> uploading to http://$HOST/update (arms stop for the update)"
CODE="$(curl -sS -o /tmp/freddy-update.txt -w '%{http_code}' --max-time 180 \
  -H "X-PIN: $PIN" -F "firmware=@$BIN" "http://$HOST/update")" \
  || die "couldn't reach $HOST. Try the IP: $0 -H 192.168.x.x"
REPLY="$(cat /tmp/freddy-update.txt 2>/dev/null || true)"
case "$CODE" in
  200) echo "    $REPLY" ;;
  403) die "wrong PIN" ;;
  *)   die "update failed (HTTP $CODE): $REPLY" ;;
esac

echo -n "==> waiting for Freddy to come back"
sleep 3
for _ in $(seq 1 30); do
  if curl -s -o /dev/null --max-time 2 "http://$HOST/"; then
    echo; echo "==> freddy v$VERSION is up at http://$HOST/"
    exit 0
  fi
  echo -n "."; sleep 1
done
echo
die "Freddy didn't answer within 30 s after the update. Check the serial monitor."
