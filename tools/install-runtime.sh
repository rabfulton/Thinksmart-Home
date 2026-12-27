#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail
cd -- "$(dirname -- "$0")/.."

case ${1:-} in
    '') mode=preview ;;
    --apply) mode=apply ;;
    -h|--help)
        echo 'Usage: ./tools/install-runtime.sh [--apply]'
        echo 'Preview or install ThinkSmart Home runtime packages over configured SSH.'
        exit 0 ;;
    *) echo 'Usage: ./tools/install-runtime.sh [--apply]' >&2; exit 2 ;;
esac
if (( $# > 1 )); then
    echo 'Usage: ./tools/install-runtime.sh [--apply]' >&2
    exit 2
fi

./tools/thinksmart-ssh "sh -s -- $mode" <<'REMOTE'
set -eu
export LC_ALL=C
. /etc/os-release
if [ "$(id -u)" != 0 ] || [ "$(dpkg --print-architecture)" != arm64 ] ||
   [ "${ID:-}" != debian ] || [ "${VERSION_ID:-}" != 13 ]; then
    echo 'Runtime setup requires root SSH access to the ARM64 Debian 13 device.' >&2
    exit 1
fi

mode=$1
set -- labwc seatd wlr-randr alsa-utils mpv libmpv2 qt6-wayland qt6-svg-plugins \
    libqt6websockets6 qml6-module-qtquick qml6-module-qtquick-controls \
    qml6-module-qtquick-templates qml6-module-qtquick-layouts \
    qml6-module-qtquick-window qml6-module-qtqml-workerscript \
    qml6-module-qtquick-virtualkeyboard qt6-virtualkeyboard-plugin
# Keep installed packages out of the explicit request. In particular, the
# device may already have custom graphics or media packages.
for package in "$@"; do
    shift
    if [ "$(dpkg-query -W -f='${db:Status-Status}' "$package" 2>/dev/null)" != installed ]; then
        set -- "$@" "$package"
    fi
done
if [ "$#" -eq 0 ]; then
    echo 'ThinkSmart Home runtime packages are already installed.'
    exit 0
fi

set -- --no-remove --no-upgrade --no-install-recommends install "$@"
plan=$(apt-get --simulate "$@") || {
    printf '%s\n' "$plan"
    echo 'APT could not install the runtime without removals. Check the Debian package lists and device packages.' >&2
    exit 1
}
printf '%s\n' "$plan"
# APT prints the previous version in brackets for any installed package it
# would change, including dependencies it would upgrade, downgrade or replace.
if printf '%s\n' "$plan" | grep -Eq '^(Remv |Purg |Inst [^ ]+ \[)'; then
    echo 'APT would change installed packages. Review the plan and preserve the working device drivers.' >&2
    exit 1
fi
if [ "$mode" = apply ]; then
    apt-get --assume-yes "$@"
fi
REMOTE
