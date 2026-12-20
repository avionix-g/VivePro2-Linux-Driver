#!/usr/bin/env bash
# Grabs one scanout frame of the HMD's CRTC, after a desktop CRTC as a pipeline control.
# Needs root (CAP_SYS_ADMIN). Prints YMAX per frame; 0 means black.
# Usage: vp2-capture OUT.png [CARD]   (control frame: OUT-control.png)
set -euo pipefail
out=${1:?usage: vp2-capture OUT.png [CARD]}
card=${2:-/dev/dri/card1}
width=${VP2_HMD_WIDTH:-4896}
crtc() { drm_info -j "$card" | jq ".[] .crtcs[] | select(.mode != null) | select($1) | .id" | head -1; }
grab() {
  ffmpeg -hide_banner -loglevel warning -y -device "$card" -f kmsgrab -crtc_id "$1" -framerate 30 -i - -frames:v 1 -update 1 \
    -vf "hwmap=derive_device=vaapi,scale_vaapi=format=bgr0,hwdownload,format=bgr0" "$2"
  ffmpeg -hide_banner -loglevel error -i "$2" -vf signalstats,metadata=print:key=lavfi.signalstats.YMAX -f null - 2>&1 |
    grep -o "YMAX=.*" | sed "s|^|crtc $1 $2 |" >&2
}
grab "$(crtc ".mode.hdisplay != $width")" "${out%.png}-control.png"
grab "$(crtc ".mode.hdisplay == $width")" "$out"
if [[ -n ${SUDO_UID:-} ]]; then chown "$SUDO_UID:$SUDO_GID" "$out" "${out%.png}-control.png"; fi
