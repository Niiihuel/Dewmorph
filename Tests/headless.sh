#!/bin/bash
# headless.sh <picture.png> [width height scale], in pixels: shows the bar in a sway of its own, without a screen, over a colored
# window that fills it and one that is tiled, and takes a picture. Nothing of the user's session is read or reached.
# Needs sway, grim and kitty; DEWMORPH_TOOLS is a root folder to take them from when they are not installed.
set -eu
root=$(cd "$(dirname "$0")/.." && pwd)
picture=$(realpath -m "$1") width=${2:-1512} height=${3:-400} scale=${4:-1}
log=${picture%.png}
points=$(awk "BEGIN { print int($width / $scale + 0.5), int($height / $scale + 0.5) }")
program=${DEWMORPH:-$root/.build/release/dewmorph}
run=$(mktemp -d "$root/.build/run.XXXX")
pids=()
finish() {
    [ ${#pids[@]} -eq 0 ] || kill "${pids[@]}" 2>/dev/null || true
    wait 2>/dev/null || true
    rm -rf "$run"
}
trap finish EXIT
if [ -n "${DEWMORPH_TOOLS:-}" ]; then
    export PATH="$DEWMORPH_TOOLS/usr/bin:$PATH"
    tools=(env LD_LIBRARY_PATH="$DEWMORPH_TOOLS/usr/lib")
fi
unset DISPLAY WAYLAND_DISPLAY WAYLAND_SOCKET SWAYSOCK DBUS_SESSION_BUS_ADDRESS
export XDG_RUNTIME_DIR=$run
cat > "$run/sway.conf" <<CONF
output HEADLESS-1 resolution ${width}x$height scale $scale
default_border none
default_floating_border none
for_window [app_id="backdrop"] floating enable, resize set $points, move absolute position 0 0
CONF
WLR_BACKENDS=headless WLR_LIBINPUT_NO_DEVICES=1 ${tools[@]+"${tools[@]}"} sway --unsupported-gpu -c "$run/sway.conf" \
    > "$log-sway.log" 2>&1 & pids+=($!)
for _ in $(seq 50); do [ -S "$run/wayland-1" ] && break; sleep 0.1; done
export WAYLAND_DISPLAY=wayland-1
"$program" > "$log.log" 2>&1 & bar=$!; pids+=($bar)
kitty --config NONE --class tiled -o background='#c04020' sleep 60 > /dev/null 2>&1 & pids+=($!)
sleep 1
${tools[@]+"${tools[@]}"} grim "${picture%.png}-tiled.png"
kitty --config NONE --class backdrop -o background='#3060a0' sleep 60 > /dev/null 2>&1 & pids+=($!)
sleep 1
${tools[@]+"${tools[@]}"} grim "$picture"
kill -0 $bar || { cat "$log.log"; exit 1; }
