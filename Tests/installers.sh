#!/bin/bash
# installers.sh: tries the installers of the greeter and of the face, from a checkout and as the package has
# them, in folders of its own: nothing of the computer is changed. Needs a build, niri, greetd and fakeroot, and
# Biopass for the face.
set -eu
root=$(cd "$(dirname "$0")/.." && pwd)
t=$(mktemp -d)
trap 'rm -rf "$t"' EXIT
fail() { echo "installers.sh: $1" >&2; exit 1; }
greeter() { SUDO_USER=$(id -un) DEWMORPH_DIR=$t/dir GREETD_CONFIG=$t/config.toml "$1" niri > /dev/null; }
echo 'command = "env A=1 agreety --cmd /bin/sh"' > "$t/config.toml"

greeter "$root/Greeter/install.sh"
[ -f "$t/dir/dewmorph" ] && [ ! -L "$t/dir/dewmorph" ] && [ -f "$t/dir/Morphglass.resources" ] || fail "no copy from a checkout"
grep -qF "env A=1 $t/dir/greeter-session" "$t/config.toml" || fail "greetd does not run it"

# As the package has it, over what was there.
mkdir -p "$t/usr/lib/dewmorph/greeter" "$t/usr/bin"
cp "$root/Greeter/"{install.sh,greeter-session,greeter.kdl} "$t/usr/lib/dewmorph/greeter"
printf '#!/bin/sh\n' > "$t/usr/lib/dewmorph/dewmorph" && chmod 755 "$t/usr/lib/dewmorph/dewmorph"
ln -s ../lib/dewmorph/greeter/install.sh "$t/usr/bin/dewmorph-greeter"
greeter "$t/usr/bin/dewmorph-greeter"
[ "$(readlink "$t/dir/dewmorph")" = "$t/usr/lib/dewmorph/dewmorph" ] || fail "no link to the package's"
grep -q 'agreety --cmd /bin/sh' "$t/dir/fallback" || fail "the login screen of before is lost"

# Without the package, the login screen of before.
printf '#!/bin/sh\necho before\n' > "$t/dir/fallback"
rm "$t/usr/lib/dewmorph/dewmorph"
[ "$("$t/dir/greeter-session")" = before ] || fail "no login screen without the package"

# The face, with a root of its own and no systemd to tell.
mkdir "$t/stub" && printf '#!/bin/sh\n' > "$t/stub/systemctl" && chmod 755 "$t/stub/systemctl"
mkdir -p "$t/root/usr/lib/security" "$t/root/var/lib/biopass/users/$(id -u)/faces"
touch "$t/root/usr/lib/security/libbiopass_pam.so" "$t/root/var/lib/biopass/users/$(id -u)/faces/one"
echo "  - polkit-1" > "$t/root/var/lib/biopass/users/$(id -u)/config.yaml"
face() { SUDO_USER=$(id -un) ROOT=$t/root PATH=$t/stub:$PATH fakeroot "$root/FaceID/install.sh" "$@" > /dev/null; }
face && [ -f "$t/root/etc/pam.d/dewmorph-face" ] || fail "no face in the lock screen"
face admin && [ -f "$t/root/etc/pam.d/polkit-1" ] || fail "no face for the administrator"
face undo && [ ! -e "$t/root/etc/pam.d/dewmorph-face" ] && [ ! -e "$t/root/etc/pam.d/polkit-1" ] || fail "it is not undone"
echo "installers.sh: all is well"
