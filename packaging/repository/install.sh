#!/bin/bash
# install.sh [package...]: adds the repository of Dewmorph to pacman, whose packages are signed, and installs the packages. Without
# any it is only added, for the ones that are installed already to be updated. As the administrator.
# This is what publish.sh writes the key and the place in.
set -euo pipefail
fingerprint=@FINGERPRINT@
server=@SERVER@

main() {
    [ "$(id -u)" -eq 0 ] || { echo 'Run it with sudo' >&2; exit 1; }
    local found
    # Not of the function: the trap comes after it.
    file=$(mktemp)
    trap 'rm -f "$file"' EXIT
    curl -fsSL "$server/dewmorph.gpg" -o "$file"
    found=$(gpg --batch --show-keys --with-colons "$file" | awk -F: '$1 == "fpr" { print $10; exit }')
    [ "$found" = "$fingerprint" ] || { echo 'The key is another one: nothing was changed' >&2; exit 1; }
    pacman-key --add "$file"
    pacman-key --lsign-key "$fingerprint"
    if ! grep -q '^\[dewmorph\]' /etc/pacman.conf; then
        cp /etc/pacman.conf /etc/pacman.conf.before-dewmorph
        printf '\n[dewmorph]\nSigLevel = Required\nServer = %s\n' "$server" >> /etc/pacman.conf
    fi
    # With the niri of Dewmorph, or pacman takes that of Arch. Where that one is installed, it asks before changing it.
    [[ " $* " != *' dewmorph-desktop '* ]] || set -- dewmorph-niri "$@"
    if [ $# -gt 0 ]; then
        pacman -Syu --needed "$@"
    else
        pacman -Sy
    fi
}

# Whole, or nothing of it: what is piped to bash may be cut.
main "$@"
