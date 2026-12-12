#!/usr/bin/env bash

# ---------------------------------------------------------------
# Installs Bazelisk as `bazel`, for distros that do not package a recent Bazel
# (Debian, Ubuntu, Fedora). Bazelisk then downloads the version of Bazel that
# is set in .bazeliskrc.
#
# Usage:
#   ./scripts/install_bazelisk.sh [directory]    # default: /usr/local/bin
# ---------------------------------------------------------------
set -euo pipefail

VERSION="1.31.0"
TARGET_DIR="${1:-/usr/local/bin}"

case "$(uname -m)" in
  x86_64)
    ARCH="amd64"
    SHA256="37c6c243a5a0d2cb6a16a74012c108c47ae9eb5c0455251881e66e7f393a4ce1"
    ;;
  aarch64)
    ARCH="arm64"
    SHA256="202bd85dfd6b427187ffa0cf4892dbae7796ddd37a66f69c75519260492c4aaf"
    ;;
  *)
    echo "There is no Bazelisk release for $(uname -m)." >&2
    exit 1
    ;;
esac

TMP_FILE="$(mktemp)"
trap 'rm -f "$TMP_FILE"' EXIT

curl -fsSL --retry 3 -o "$TMP_FILE" \
  "https://github.com/bazelbuild/bazelisk/releases/download/v${VERSION}/bazelisk-linux-${ARCH}"
echo "${SHA256}  ${TMP_FILE}" | sha256sum --check --quiet

install -D -m 755 "$TMP_FILE" "${TARGET_DIR}/bazel"
echo "Installed Bazelisk ${VERSION} to ${TARGET_DIR}/bazel"
