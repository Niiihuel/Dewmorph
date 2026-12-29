#!/bin/bash
# install.sh: makes the lock screen of Dewmorph the login screen too, with greetd and niri, for who runs this:
#   sudo Greeter/install.sh niri
# enters niri, or another of /usr/share/wayland-sessions. Run it again after building, to enter another, or
# to take a new wallpaper. The login screen of before stays for when this one fails.
set -euo pipefail
source=$(cd "$(dirname "$0")" && pwd)
build=$source/../.build/release
dir=${DEWMORPH_DIR:-/usr/local/lib/dewmorph} config=${GREETD_CONFIG:-/etc/greetd/config.toml}
session=/usr/share/wayland-sessions/${1:-}.desktop
user=${SUDO_USER:-}
fail() { echo "install.sh: $1" >&2; exit 1; }

[ -n "${1:-}" ] && [ -f "$session" ] || fail "which session? $(cd /usr/share/wayland-sessions && ls | sed 's/\.desktop$//' | tr '\n' ' ')"
[ -n "$user" ] && [ "$user" != root ] || fail "run it with sudo, as who enters"
[ -x "$build/dewmorph" ] || fail "build it first"
command -v niri > /dev/null || fail "it needs niri"
[ -f "$config" ] || fail "it needs greetd"
old=$(sed -nE 's/^command *= *"(env( [A-Za-z_]+=[^ "]*)+ )?([^"]*)".*/\3/p' "$config" | head -1)
[ -n "$old" ] || fail "there is no command in $config"
command=$(sed -n 's/^Exec=//p' "$session" | head -1 | xargs -n 1 printf '"%s" ')

install -d "$dir"
install -m 755 "$build/dewmorph" "$source/greeter-session" "$dir"
install -m 644 "$build/Morphglass.resources" "$dir"
sed "s#@DIR@#$dir#; s#@USER@#$user#; s#@COMMAND@#$command#" "$source/greeter.kdl" > "$dir/greeter.kdl"
niri validate -c "$dir/greeter.kdl" > /dev/null 2>&1 || fail "niri does not take $dir/greeter.kdl"

# The login screen cannot read the folder of the user.
setting() { runuser -u "$user" -- env HOME="$(getent passwd "$user" | cut -d: -f6)" gsettings get "$1" "$2" 2> /dev/null | tr -d "'"; }
key=picture-uri
[ "$(setting org.gnome.desktop.interface color-scheme || true)" = prefer-dark ] && key=picture-uri-dark
uri=$(setting org.gnome.desktop.background $key || true)
picture=$(printf '%b' "${uri//%/\\x}")
rm -f "$dir/wallpaper"
[ -f "${picture#file://}" ] && install -m 644 "${picture#file://}" "$dir/wallpaper"

# Last, when all the rest is there.
if [ "$old" != "$dir/greeter-session" ]; then
    printf '#!/bin/sh\nexec %s\n' "$old" > "$dir/fallback"
    chmod 755 "$dir/fallback"
    cp "$config" "$config.before-dewmorph"
    sed -i -E "s#^(command *= *\"(env( [A-Za-z_]+=[^ \"]*)+ )?)[^\"]*\"#\1$dir/greeter-session\"#" "$config"
fi
echo "The next start of the computer has it. To go back: sudo cp $config.before-dewmorph $config"
