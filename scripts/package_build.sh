#!/usr/bin/env bash

# ---------------------------------------------------------------
# Release build for distro packaging. Used by arch/PKGBUILD, debian/rules and
# fedora/husky-panel.spec.
#
# Distros hand their compiler and linker flags over through CFLAGS & co. Bazel
# ignores these on purpose, hence they are translated to Bazel options here.
#
# Usage:
#   ./scripts/package_build.sh [additional Bazel options]
#
# The result is bazel-bin/src/husky-panel, to be installed by install.sh.
# ---------------------------------------------------------------
set -euo pipefail

cd "$(dirname "${BASH_SOURCE[0]}")/.."

if ! command -v bazel >/dev/null 2>&1; then
  echo "bazel was not found. Please install Bazel or Bazelisk, see" \
    "docs/build_instructions." >&2
  exit 1
fi

FLAGS=()

add_flags() {
  # $1: Bazel option
  # $2: space separated flags
  local flag
  local -a list
  read -ra list <<< "${2//$'\n'/ }"
  for flag in "${list[@]}"; do
    FLAGS+=("$1=$flag")
  done
}

# Bazel's toolchain and most distros both define _FORTIFY_SOURCE. Drop the
# former, or every file triggers a redefinition warning.
if [[ "${CPPFLAGS:-} ${CXXFLAGS:-}" == *_FORTIFY_SOURCE=* ]]; then
  FLAGS+=("--copt=-U_FORTIFY_SOURCE")
fi

add_flags --copt "${CPPFLAGS:-}"
add_flags --conlyopt "${CFLAGS:-}"
add_flags --cxxopt "${CXXFLAGS:-}"
add_flags --linkopt "${LDFLAGS:-}"

# Read by the linker specs of Fedora (package notes).
for var in RPM_ARCH RPM_PACKAGE_NAME RPM_PACKAGE_VERSION RPM_PACKAGE_RELEASE; do
  if [[ -n "${!var:-}" ]]; then
    FLAGS+=("--action_env=$var")
  fi
done

# --batch: do not leave a server behind in the packaging environment.
set -x
exec bazel --batch build -c opt "${FLAGS[@]}" "$@" //:husky-panel
