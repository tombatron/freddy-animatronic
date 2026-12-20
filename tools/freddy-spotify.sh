#!/usr/bin/env bash
# Make Freddy a Spotify Connect speaker: "Freddy" shows up in the Spotify app's device list,
# and whatever you play on it comes out of Freddy.
#
#   tools/freddy-spotify.sh                 # uses freddy.local
#   tools/freddy-spotify.sh -H 192.168.86.54
#   FREDDY_SPOTIFY_NAME="Freddy Fazbear" tools/freddy-spotify.sh
#
# Runs on any always-on computer on the same network (your desktop for now, the home server
# later). Needs: librespot (an open-source Spotify Connect receiver: `cargo install librespot`
# or your distro's package), ffmpeg, python3, and Spotify Premium.
#
# Pause or skip in Spotify works as usual. STOP on Freddy quiets him until you next pause or skip.
# Ctrl-C to quit. If anything in the chain dies (Freddy reboots, WiFi drops), it starts again.
set -uo pipefail

HOST="${FREDDY_HOST:-freddy.local}"
NAME="${FREDDY_SPOTIFY_NAME:-Freddy}"
while getopts "H:h" opt; do
  case "$opt" in
    H) HOST="$OPTARG" ;;
    *) sed -n '2,15p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
  esac
done

DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
for c in librespot ffmpeg python3; do
  command -v "$c" >/dev/null || { echo "error: $c not found" >&2; exit 1; }
done

trap 'echo; exit 0' INT TERM
echo "==> Spotify Connect speaker \"$NAME\" -> Freddy at $HOST (Ctrl-C to quit)"
while true; do
  # librespot's pipe output is 44.1 kHz stereo 16-bit; Freddy's music stream is 24 kHz mono.
  librespot --name "$NAME" --device-type speaker --backend pipe --bitrate 160 --disable-audio-cache \
    | ffmpeg -v error -f s16le -ar 44100 -ac 2 -i - -f s16le -ar 24000 -ac 1 - \
    | python3 "$DIR/freddy-sound.py" -H "$HOST" --music stream -
  echo "==> stream ended; restarting in 3 s" >&2
  sleep 3
done
