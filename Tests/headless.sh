#!/bin/bash
# headless.sh <picture.png> [width height scale], in pixels: shows the bar in a sway of its own, without a screen, over a colored
# window that fills it and one that is tiled, and takes a picture, and others over the tiled one and while the volume
# changes, while a player that is not real plays, and with notifications, which it also sends and takes back. The volume is of a PipeWire of its own with an output that is not
# real, the player, the battery, the Wi-Fi, the Bluetooth and logind are in a D-Bus of its own, and the windows that the
# header tells of are not real: neither the user's session nor the computer's sound and radios are reached.
# Needs sway, grim, kitty, bubblewrap, PipeWire, WirePlumber, dbus-daemon, notify-send, busctl and PyGObject; DEWMORPH_TOOLS is a root folder to take the first two
# from when they are not installed.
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
unset DISPLAY WAYLAND_DISPLAY WAYLAND_SOCKET SWAYSOCK AQUA_SOCKET_PATH HYPRLAND_INSTANCE_SIGNATURE DBUS_SESSION_BUS_ADDRESS PIPEWIRE_REMOTE PIPEWIRE_RUNTIME_DIR
export XDG_RUNTIME_DIR=$run

mkdir -p "$run/config/pipewire/pipewire.conf.d" "$run/config/wireplumber/wireplumber.conf.d"
cat > "$run/config/pipewire/pipewire.conf.d/output.conf" <<CONF
context.objects = [ { factory = adapter args = {
    factory.name = support.null-audio-sink node.name = output media.class = Audio/Sink audio.position = [ FL FR ]
} } ]
CONF
cat > "$run/config/wireplumber/wireplumber.conf.d/no-devices.conf" <<CONF
wireplumber.profiles = { main = {
    monitor.alsa = disabled monitor.alsa-midi = disabled monitor.bluez = disabled monitor.bluez-midi = disabled
    monitor.v4l2 = disabled monitor.libcamera = disabled
} }
CONF
sound=(bwrap --dev-bind / / --tmpfs /dev/snd --tmpfs /run/dbus --die-with-parent
    env XDG_CONFIG_HOME="$run/config" XDG_STATE_HOME="$run/state" XDG_CACHE_HOME="$run/cache")
"${sound[@]}" pipewire > "$log-pipewire.log" 2>&1 & pids+=($!)
for _ in $(seq 50); do [ -S "$run/pipewire-0" ] && break; sleep 0.1; done
"${sound[@]}" wireplumber > "$log-wireplumber.log" 2>&1 & pids+=($!)
for _ in $(seq 50); do wpctl get-volume @DEFAULT_AUDIO_SINK@ > /dev/null 2>&1 && break; sleep 0.1; done

cat > "$run/bus.conf" <<CONF
<busconfig><type>session</type><listen>unix:path=$run/bus</listen><policy context="default">
<allow send_destination="*" eavesdrop="true"/><allow eavesdrop="true"/><allow own="*"/></policy></busconfig>
CONF
dbus-daemon --config-file="$run/bus.conf" --nofork > "$log-dbus.log" 2>&1 & pids+=($!)
for _ in $(seq 50); do [ -S "$run/bus" ] && break; sleep 0.1; done
export DBUS_SESSION_BUS_ADDRESS=unix:path=$run/bus DBUS_SYSTEM_BUS_ADDRESS=unix:path=$run/bus
python3 "$root/Tests/system.py" < /dev/null > /dev/null 2> "$log-system.log" & pids+=($!)
export HYPRLAND_INSTANCE_SIGNATURE=tests
python3 "$root/Tests/compositor.py" > /dev/null 2> "$log-compositor.log" & pids+=($!)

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
bwrap --dev-bind / / --tmpfs /run/dbus --ro-bind /dev/null /dev/rfkill --die-with-parent \
    env GSETTINGS_BACKEND=keyfile XDG_CONFIG_HOME="$run/config" XDG_STATE_HOME="$run/state" "$program" > "$log.log" 2>&1 & bar=$!; pids+=($bar)
kitty --config NONE --class tiled -o background='#c04020' sleep 60 > /dev/null 2>&1 & pids+=($!)
sleep 1
${tools[@]+"${tools[@]}"} grim "${picture%.png}-tiled.png"
kitty --config NONE --class backdrop -o background='#3060a0' sleep 60 > /dev/null 2>&1 & pids+=($!)
sleep 1
${tools[@]+"${tools[@]}"} grim "$picture"
wpctl set-volume @DEFAULT_AUDIO_SINK@ 0.6
sleep 0.8
${tools[@]+"${tools[@]}"} grim "${picture%.png}-volume.png"
python3 "$root/Tests/player.py" music "file://$picture" > /dev/null 2>&1 & pids+=($!)
sleep 3
${tools[@]+"${tools[@]}"} grim "${picture%.png}-media.png"
notify-send -a kitty "A notification" "What it tells"
number=$(notify-send -p -a nobody -i "$picture" -h string:desktop-entry:kitty "Another one" "With a <b>picture</b> &amp; more")
sleep 0.8
${tools[@]+"${tools[@]}"} grim "${picture%.png}-notifications.png"
take=(busctl --address="$DBUS_SESSION_BUS_ADDRESS" call org.freedesktop.Notifications /org/freedesktop/Notifications
    org.freedesktop.Notifications CloseNotification u "$number")
"${take[@]}" || { echo "A notification cannot be taken back"; exit 1; }
! "${take[@]}" 2> /dev/null || { echo "A notification that was taken back is still there"; exit 1; }
kill -0 $bar || { cat "$log.log"; exit 1; }
