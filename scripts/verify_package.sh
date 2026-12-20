#!/usr/bin/env bash

# ---------------------------------------------------------------
# Installs a HuskyPanel package and checks that it works. Meant for CI: run it
# as root, in a pristine container of the distro the package was built for.
#
# Usage:
#   ./scripts/verify_package.sh <package.deb|package.rpm|package.pkg.tar.zst|package.pkg>
# ---------------------------------------------------------------
set -euo pipefail

fail() {
  echo "FAILED: $1" >&2
  exit 1
}

[[ $# -eq 1 && -f "$1" ]] || fail "expected exactly one package, got: $*"
PACKAGE="$(realpath "$1")"

# ======================== Install ========================

# Recommended packages are skipped, as the panel has to work without them.
case "$PACKAGE" in
  *.deb)
    DEPENDS="$(dpkg-deb -f "$PACKAGE" Depends | sed 's/, */\n/g')"
    apt-get update
    apt-get install -y --no-install-recommends "$PACKAGE"
    ;;
  *.rpm)
    DEPENDS="$(rpm -qp --requires "$PACKAGE")"
    dnf install -y --setopt=install_weak_deps=False "$PACKAGE"
    ;;
  *.pkg.tar.zst)
    DEPENDS="$(LC_ALL=C pacman -Qip "$PACKAGE" | sed -n 's/^Depends On *: //p' | tr -s ' ' '\n')"
    # Never install on top of outdated packages, Arch does not support that.
    pacman -Syu --noconfirm
    pacman -U --noconfirm "$PACKAGE"
    ;;
  *.pkg)
    DEPENDS="$(pkg info -d -F "$PACKAGE")"
    pkg add "$PACKAGE"
    pkg check -d husky-panel
    pkg check -s husky-panel
    ;;
  *) fail "unknown package type: $PACKAGE" ;;
esac

# ======================== Dependencies ========================

echo "Runtime dependencies:"
echo "$DEPENDS" | sed 's/^/  /'

# Build dependencies must not leak into the package. Their names differ between
# releases (e.g. qt6-wayland-dev-tools is gone since Qt 6.10), which makes the
# package impossible to install.
if grep -E -- '-(dev|devel|dev-tools)( |$)|^(cmake|bazel|build-essential|extra-cmake-modules|qtcreator)( |$)' <<< "$DEPENDS"; then
  fail "the package depends on the build dependencies above"
fi

BINARY="$(command -v husky-panel)" || fail "husky-panel is not in \$PATH"
if ldd "$BINARY" | grep "not found"; then
  fail "the shared libraries above are missing"
fi

# ======================== Start ========================

# Load the real QML interface, without a display. The panel keeps running until
# timeout(1) stops it, which is reported as 124.
LOG="$(mktemp)"
STATUS=0
QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software \
  timeout 10 "$BINARY" > "$LOG" 2>&1 || STATUS=$?
cat "$LOG"

if grep -E 'module ".*" is not installed|Type .* unavailable|failed to load component' "$LOG"; then
  fail "the QML interface could not be loaded"
fi
[[ $STATUS -eq 124 ]] || fail "husky-panel exited on its own with status $STATUS"

echo "OK: $(basename "$PACKAGE")"
