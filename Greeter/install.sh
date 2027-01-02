#!/bin/bash
# install.sh: makes the lock screen of Dewmorph the login screen too, with greetd and niri, for who runs this:
#   sudo Greeter/install.sh niri        from a checkout, which it leaves a copy of
#   sudo dewmorph-greeter niri          from the package, whose updates it follows
# enters niri, or another of /usr/share/wayland-sessions. Run it again to enter another, or
# after building. The login screen of before stays for when this one fails.
set -euo pipefail
source=$(dirname "$(realpath "$0")")
# The package has the program over this folder.
build=$source/.. packaged=1
[ -x "$build/dewmorph" ] || build=$source/../.build/release packaged=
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
# In the place of what was there, and not through it.
rm -f "$dir/dewmorph" "$dir/Morphglass.resources"
install -m 755 "$source/greeter-session" "$dir"
if [ -n "$packaged" ]; then
    ln -s "$(realpath "$build/dewmorph")" "$dir/dewmorph"
else
    install -m 755 "$build/dewmorph" "$dir"
    install -m 644 "$build/Morphglass.resources" "$dir"
fi
sed "s#@DIR@#$dir#; s#@USER@#$user#; s#@COMMAND@#$command#" "$source/greeter.kdl" > "$dir/greeter.kdl"
niri validate -c "$dir/greeter.kdl" > /dev/null 2>&1 || fail "niri does not take $dir/greeter.kdl"

# The login screen cannot read the folder of the user.
setting() { runuser -u "$user" -- env HOME="$(getent passwd "$user" | cut -d: -f6)" gsettings get "$1" "$2" 2> /dev/null | tr -d "'"; }
key=picture-uri
[ "$(setting org.gnome.desktop.interface color-scheme || true)" = prefer-dark ] && key=picture-uri-dark
uri=$(setting org.gnome.desktop.background $key || true)
picture=$(printf '%b' "${uri//%/\\x}")
# The shell of the user writes it from here on, as it changes, and what it wrote stays.
if [ "$(stat -c %U "$dir/wallpaper" 2> /dev/null)" != "$user" ]; then
    rm -f "$dir/wallpaper"
    [ -f "${picture#file://}" ] || picture=/dev/null
    install -m 644 -o "$user" "${picture#file://}" "$dir/wallpaper"
fi

# Last, when all the rest is there.
if [ "$old" != "$dir/greeter-session" ]; then
    printf '#!/bin/sh\nexec %s\n' "$old" > "$dir/fallback"
    chmod 755 "$dir/fallback"
    cp "$config" "$config.before-dewmorph"
    sed -i -E "s#^(command *= *\"(env( [A-Za-z_]+=[^ \"]*)+ )?)[^\"]*\"#\1$dir/greeter-session\"#" "$config"
fi
echo "The next start of the computer has it. To go back: sudo cp $config.before-dewmorph $config"
