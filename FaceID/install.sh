#!/bin/bash
# install.sh: lets Dewmorph know its user by the face, with Biopass (https://github.com/phucvinh57/biopass):
#   sudo FaceID/install.sh          in the lock screen (`sudo dewmorph-faceid` from the package)
#   sudo FaceID/install.sh admin    also when a program asks for an administrator, once a face is saved
#   sudo FaceID/install.sh undo     neither, as before
# The password is always taken too. It does not change how one logs in, nor sudo.
set -euo pipefail
# The recipe of Biopass 2.2.1, which has the sum of what it downloads. Read the changes before a newer one.
recipe=https://aur.archlinux.org/biopass-bin.git commit=1d63f29c51daa5c09e05d1e167db316f47d32968
root=${ROOT:-} mark="# Of Dewmorph: FaceID/install.sh"
face=$root/etc/pam.d/dewmorph-face admin=$root/etc/pam.d/polkit-1
unit=$root/etc/systemd/system/polkit-agent-helper@.service.d/dewmorph.conf
fail() { echo "install.sh: $1" >&2; exit 1; }
ours() { [ ! -e "$1" ] || grep -qxF "$mark" "$1"; }
# All of it or nothing.
put() { mkdir -p "$(dirname "$1")"; { echo "$mark"; cat; } > "$1.new"; chmod 644 "$1.new"; mv "$1.new" "$1"; }

user=${SUDO_USER:-}
[ "$(id -u)" = 0 ] && [ -n "$user" ] && [ "$user" != root ] || fail "run it with sudo, as who is to be known"
for file in "$face" "$admin" "$unit"; do ours "$file" || fail "$file is of something else, and it is left as it is"; done

case ${1:-} in
"")
    if ! pacman -Q biopass-bin > /dev/null 2>&1; then
        pacman -S --needed --asdeps fprintd webkit2gtk-4.1 gtk3 gst-plugins-good libjpeg-turbo libyaml tpm2-tss libxcrypt-compat patchelf git
        work=$(runuser -u "$user" -- mktemp -d)
        trap 'rm -rf "$work"' EXIT
        runuser -u "$user" -- git clone -q "$recipe" "$work/biopass"
        runuser -u "$user" -- git -C "$work/biopass" checkout -q "$commit"
        (cd "$work/biopass" && runuser -u "$user" -- env HOME="$work" PKGDEST="$work" makepkg)
        pacman -U "$work"/biopass-bin-*.pkg.tar.*
    fi
    [ -e "$root/usr/lib/security/libbiopass_pam.so" ] || fail "Biopass is not where it should be"
    # A service of its own: a mistake here only leaves the password.
    put "$face" <<< $'auth required libbiopass_pam.so quiet\naccount required pam_permit.so'
    cat <<'TEXT'
Now open Biopass, as the user and not with sudo:
  1. AI Models: install those that it recommends.
  2. Face, Camera Profiles: the color camera as "Camera" and the infrared one as "IR Camera".
  3. Capture your face a few times, and Save.
Then lock the screen and press a key.
TEXT
    ;;
admin)
    data=$root/var/lib/biopass/users/$(id -u "$user")
    [ -e "$face" ] && [ -n "$(ls "$data/faces" 2> /dev/null)" ] || fail "install it and save a face first"
    # What checks the password has no cameras. As in the guide of Biopass.
    put "$unit" <<'TEXT'
[Service]
PrivateDevices=no
DevicePolicy=auto
DeviceAllow=char-video4linux rw
DeviceAllow=char-media rw
DeviceAllow=char-drm rw
DeviceAllow=/dev/uinput rw
TEXT
    # Biopass does nothing for these two unless it is told to.
    sed -i -E "/^ *- *[\"']?(polkit-1|pkexec)[\"']? *$/d" "$data/config.yaml"
    put "$admin" <<'TEXT'
auth       sufficient   libbiopass_pam.so quiet
auth       include      system-auth
account    include      system-auth
password   include      system-auth
session    include      system-auth
TEXT
    systemctl daemon-reload
    echo "A face grants the rights of an administrator now. To go back: sudo $0 undo"
    ;;
undo)
    rm -f "$face" "$admin" "$unit"
    rmdir "$(dirname "$unit")" 2> /dev/null || true
    systemctl daemon-reload
    echo "Only the password is taken now. The program and the faces are still there: sudo pacman -Rs biopass-bin, and sudo rm -r /var/lib/biopass"
    ;;
*) fail "it is nothing, admin or undo" ;;
esac
