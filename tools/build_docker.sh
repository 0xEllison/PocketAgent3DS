#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
# This digest is the official image actually used for the delivered build.
image="${DEVKIT_IMAGE:-devkitpro/devkitarm@sha256:116afba8df8453961de2936ffab20dd441edf4d682856c1ec8b0e53d7ed0bbf5}"
docker run --rm -u "$(id -u):$(id -g)" -v "$PWD:/project" -w /project "$image" make -j2 "$@"
