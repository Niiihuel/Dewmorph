#!/bin/bash
# build.sh: makes the packages of what is committed, to publish them. As `makepkg` in packaging/arch, where it leaves them, but in
# a folder that is nobody's, and for any processor: a package tells where it was made, and what was installed there, and some have
# makepkg.conf build only for their own.
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
work=$(mktemp -d /var/tmp/dewmorph.XXXXXX)
trap 'rm -rf "$work"' EXIT
git clone --quiet --no-local "$root" "$work/dewmorph"
cat > "$work/pacman" <<'PACMAN'
#!/bin/bash
[ "$*" = -Qi ] || exec pacman "$@"
PACMAN
chmod +x "$work/pacman"
cat > "$work/makepkg.conf" <<'CONFIGURATION'
source /etc/makepkg.conf
CFLAGS="${CFLAGS//-march=native/} -march=x86-64 -mtune=generic"
CXXFLAGS="${CXXFLAGS//-march=native/} -march=x86-64 -mtune=generic"
CONFIGURATION
mkdir "$work/packages" "$work/sources" "$work/temporary"
cd "$work/dewmorph/packaging/arch"
TMPDIR="$work/temporary" PACMAN="$work/pacman" PACKAGER=Dewmorph PKGDEST="$work/packages" SRCDEST="$work/sources" \
    BUILDDIR="$work/build" makepkg --cleanbuild --config "$work/makepkg.conf"
if grep -rlaF "$HOME" "$work/packages" "$work/build"/*/pkg; then
    echo 'These name the folder of the user' >&2
    exit 1
fi
mv "$work/packages/"*.pkg.tar.zst "$root/packaging/arch/"
