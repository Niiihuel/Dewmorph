#!/bin/bash
# publish.sh <folder>: makes in it the repository of pacman with the packages that build.sh left in packaging/arch, those of the
# version that the PKGBUILD has, and that of niri in its folder, signed. With --upload, it is published after that, for the
# computers that have it to find it in "Software Update", which shows what is in packaging/notes/<version>, if there is something:
# `notes.md`, with its pictures and its videos, as a release of Dewmorph. It needs the secret key DEWMORPH_KEY, by its whole
# fingerprint, and `gh` to publish.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
# A release that is always the same one, whose files are the repository.
home=${DEWMORPH_REPOSITORY:-Niiihuel/dewmorph-packages}
release=x86_64
project=Niiihuel/Dewmorph
uploads=false
if [ "${1:-}" = --upload ]; then
    uploads=true
    shift
fi
[ $# -eq 1 ] || { sed -n '2,6s/^# //p' "$0"; exit 1; }
key=${DEWMORPH_KEY:?It is the fingerprint of the key that signs the packages}
[[ $key =~ ^[0-9A-F]{40}$ ]] || { echo 'DEWMORPH_KEY has to be the whole fingerprint' >&2; exit 1; }

mkdir -p "$1"
cd "$1"
[ -z "$(ls -A)" ] || { echo "$1 is not empty" >&2; exit 1; }
version=$(. "$here/../arch/PKGBUILD" && echo "$pkgver-$pkgrel")
names=$(. "$here/../arch/PKGBUILD" && echo "${pkgname[*]}")
files=()
niri=niri/$(. "$here/../arch/niri/PKGBUILD" && echo "$pkgname-$pkgver-$pkgrel")
for name in $(printf "%s-$version " $names) "$niri"; do
    found=("$here/../arch/$name"-*.pkg.tar.zst)
    [ -e "${found[0]}" ] || { echo "$name is not made: run build.sh" >&2; exit 1; }
    cp "${found[0]}" .
    files+=("$(basename "${found[0]}")")
done
for file in "${files[@]}"; do
    gpg --batch --yes --local-user "$key" --detach-sign --no-armor "$file"
done
repo-add --quiet --sign --key "$key" dewmorph.db.tar.gz "${files[@]}"
# What is published has no links.
for file in dewmorph.db dewmorph.db.sig dewmorph.files dewmorph.files.sig; do
    cp --remove-destination "$(readlink -f "$file")" "$file"
done
rm -f dewmorph.*.tar.gz dewmorph.*.tar.gz.sig dewmorph.*.old*
gpg --batch --export "$key" > dewmorph.gpg
sed "s/@FINGERPRINT@/$key/; s|@SERVER@|https://github.com/$home/releases/download/$release|" "$here/install.sh" > install.sh

if $uploads; then
    gh release view "$release" --repo "$home" > /dev/null
    # Before the packages, for whoever finds them to find what they bring.
    notes="$here/../notes/$version"
    if [ -d "$notes" ] && ! gh release view "v$version" --repo "$project" > /dev/null 2>&1; then
        mapfile -t media < <(find "$notes" -type f ! -name notes.md)
        gh release create "v$version" --repo "$project" --target "$(git -C "$here" rev-parse HEAD)" \
            --title "Dewmorph $version" --notes-file "$notes/notes.md" -- "${media[@]}"
    fi
    # The list goes last, for it not to name what is not there yet.
    gh release upload "$release" --repo "$home" --clobber -- *.pkg.tar.zst *.pkg.tar.zst.sig dewmorph.gpg install.sh
    gh release upload "$release" --repo "$home" --clobber -- dewmorph.files dewmorph.files.sig dewmorph.db.sig dewmorph.db
fi
echo "Dewmorph $version is in $1"
