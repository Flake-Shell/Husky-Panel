#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only
set -euo pipefail

cd "$(dirname "${BASH_SOURCE[0]}")/.."
if [[ $(uname -s) != FreeBSD ]]; then
    echo "Run this script on FreeBSD." >&2
    exit 1
fi

name=husky-panel
pkgver=$(sed -n 's/^pkgver=//p' arch/PKGBUILD)
pkgrel=$(sed -n 's/^pkgrel=//p' arch/PKGBUILD)
if [[ ! $pkgver =~ ^[0-9][0-9A-Za-z._]*$ || ! $pkgrel =~ ^[1-9][0-9]*$ ]]; then
    echo "Invalid FreeBSD package version: $pkgver-$pkgrel" >&2
    exit 1
fi

branch=${FREEBSD_PKG_BRANCH:-}
case "$branch" in
    ""|quarterly|latest) ;;
    *) echo "Unknown FreeBSD package repository branch: $branch" >&2; exit 1 ;;
esac

qt_version=$(pkg-config --modversion Qt6Core)
if [[ ! $qt_version =~ ^6\.[0-9]+\.[0-9]+$ ]]; then
    echo "Invalid Qt version: $qt_version" >&2
    exit 1
fi

version=${pkgver}_${pkgrel}
release=$(freebsd-version -u)
dist="$PWD/dist"
mkdir -p "$dist"
work=$(mktemp -d "$dist/.package.XXXXXXXX")
trap 'rm -rf -- "$work"' EXIT

JAVA_HOME=${JAVA_HOME:-/usr/local/openjdk21} ./scripts/package_build.sh --shell_executable="$BASH" "$@"
./scripts/install.sh --prefix /usr/local --destdir "$work/stage"
mkdir -p "$work/stage/usr/local/share/licenses/$name"
install -m 644 COPYING "$work/stage/usr/local/share/licenses/$name/COPYING"

{
    cat <<MANIFEST
name: "$name"
version: "$version"
origin: "x11/$name"
comment: "Wayland panel for Flake Shell"
desc: "A Wayland desktop panel built with Qt 6 and QML."
maintainer: "root@charofstring.cc"
www: "https://github.com/Flake-Shell/Husky-Panel"
prefix: "/usr/local"
categories: ["x11"]
licenselogic: "single"
licenses: ["GPLv3"]
annotations: { qt_version: "$qt_version" }
deps: {
MANIFEST
    for dependency in glib kf6-kservice libdbusmenu-lxqt libxcb libxkbcommon plasma6-layer-shell-qt pulseaudio qt6-base qt6-declarative qt6-wayland wayland; do
        pkg query '  "%n": { origin: "%o", version: "%v" }' "$dependency"
    done
    echo '}'
} > "$work/+MANIFEST"

{
    printf '%s\n' '@owner root' '@group wheel'
    cd "$work/stage/usr/local"
    find . -type f | LC_ALL=C sort | sed 's|^\./||'
} > "$work/plist"
pkg create -m "$work" -r "$work/stage" -p "$work/plist" -o "$work"
package="$name-$version-freebsd${release%%.*}-$(uname -m)-qt$qt_version${branch:+-$branch}.pkg"
mv -- "$work/$name-$version.pkg" "$dist/$package"
