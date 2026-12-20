#!/usr/bin/env bash

# ---------------------------------------------------------------
# Installs an already built HuskyPanel.
#
# Usage:
#   bazel run -c opt //:install -- [options]
#   ./scripts/install.sh --binary <path> [options]
#
# Options:
#   --prefix <dir>       Installation prefix (default: /usr/local)
#   --destdir <dir>      Staging directory prepended to every path
#   --binary <path>      The husky-panel binary (default: bazel-bin/src/husky-panel)
#   --no-kwin-plugin     Do not install the KWin app-bridge script plugin
#   --sudo               Use sudo for writing to the destination
# ---------------------------------------------------------------
set -euo pipefail

PREFIX="/usr/local"
DESTDIR="${DESTDIR:-}"
BINARY="bazel-bin/src/husky-panel"
INSTALL_KWIN_PLUGIN=true
SUDO=()

KWIN_PLUGIN_ID="marcus-app-bridge"
KWIN_PLUGIN_SRC="plugins/kde/app-bridge"

usage() {
  sed -n '4,16p' "$0" | sed -E 's/^# ?//'
}

# `bazel run` starts in the runfiles directory, which holds the binary and the
# plugin. Paths given by the user are relative to where they called it from.
if [[ -n "${BUILD_WORKSPACE_DIRECTORY:-}" ]]; then
  BINARY="src/husky-panel"
fi

from_caller() {
  case "$1" in
    /*) echo "$1" ;;
    *) echo "${BUILD_WORKING_DIRECTORY:-$PWD}/$1" ;;
  esac
}

while [[ $# -gt 0 ]]; do
  case "$1" in
    --prefix|--destdir|--binary)
      if [[ $# -lt 2 ]]; then
        echo "Missing value for $1" >&2
        exit 1
      fi
      case "$1" in
        --prefix) PREFIX="$2" ;;
        --destdir) DESTDIR="$(from_caller "$2")" ;;
        --binary) BINARY="$(from_caller "$2")" ;;
      esac
      shift 2
      ;;
    --no-kwin-plugin) INSTALL_KWIN_PLUGIN=false; shift ;;
    --sudo) SUDO=(sudo); shift ;;
    -h|--help) usage; exit 0 ;;
    *)
      echo "Unknown argument: $1" >&2
      usage >&2
      exit 1
      ;;
  esac
done

# Outside of `bazel run`, everything is relative to the project root.
if [[ -z "${BUILD_WORKSPACE_DIRECTORY:-}" ]]; then
  cd "$(dirname "${BASH_SOURCE[0]}")/.."
fi

if [[ ! -x "$BINARY" ]]; then
  echo "\"$BINARY\" was not found. Build it first: bazel build -c opt //:husky-panel" >&2
  exit 1
fi

install_file() {
  # $1: mode
  # $2: source
  # $3: destination, relative to the prefix
  local dest="${DESTDIR}${PREFIX}/$3"
  echo "Installing ${dest}"
  # Sources are symlinks under `bazel run`; install(1) follows them.
  "${SUDO[@]}" mkdir -p "$(dirname "$dest")"
  "${SUDO[@]}" install -m "$1" "$2" "$dest"
}

install_file 755 "$BINARY" "bin/husky-panel"

if $INSTALL_KWIN_PLUGIN; then
  for file in metadata.json contents/code/main.js; do
    install_file 644 "${KWIN_PLUGIN_SRC}/${file}" \
      "share/kwin/scripts/${KWIN_PLUGIN_ID}/${file}"
  done
fi
