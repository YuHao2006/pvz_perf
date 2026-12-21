#!/bin/sh
set -eu

fail() {
  printf '%s\n' "$1" >&2
  if [ "${PVZ_DESKTOP_LAUNCH:-}" = 1 ]; then
    if command -v zenity >/dev/null; then
      zenity --error --title=pvz_perf --text="$1"
    elif command -v kdialog >/dev/null; then
      kdialog --title pvz_perf --error "$1"
    elif command -v notify-send >/dev/null; then
      notify-send pvz_perf "$1"
    fi
  fi
  exit 1
}

root=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
case $(uname -m) in
  x86_64) arch=x64 ;;
  aarch64|arm64) arch=arm64 ;;
  *) fail 'Unsupported CPU architecture.' ;;
esac

if [ ! -f "$root/main.pak64" ] || [ ! -r "$root/main.pak64" ]; then
  fail 'Place the matching main.pak64 next to play.sh.'
fi
libdir="$root/lib/$arch"
export PVZ_BASS_LIBRARY="$libdir/libbass.so"
export LD_LIBRARY_PATH="$libdir${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export PVZ_APPDATA_DIR="${PVZ_APPDATA_DIR:-$root/data}"

backend=
case ${1-} in
  --vulkan10) backend=vulkan10; shift ;;
  --vulkan13) backend=vulkan13; shift ;;
esac
if [ -z "$backend" ]; then
  for candidate in vulkan13 vulkan10; do
    engine="$root/bin/$arch/$candidate"
    if [ -x "$engine/pvz_perf" ] && (cd "$engine" && ./pvz_perf --probe-renderer) 2>/dev/null; then
      backend=$candidate
      break
    fi
  done
fi
if [ -z "$backend" ]; then
  fail "No compatible renderer could start on $arch."
fi

engine="$root/bin/$arch/$backend"
if [ ! -x "$engine/pvz_perf" ]; then
  fail "Renderer $backend is unavailable on $arch."
fi
export PVZ_RESOURCE_ARCHIVE="$root/main.pak64"
cd "$engine"
exec ./pvz_perf "$@"
