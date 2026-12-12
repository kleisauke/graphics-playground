#!/usr/bin/env bash
set -e

SOURCE_DIR=$PWD

# Build within the mounted volume, handy for debugging
# and ensures that dependencies are not being rebuilt
BUILD_DIR=$SOURCE_DIR/build

DEPS=$BUILD_DIR/deps
rm -rf $DEPS/
mkdir -p $DEPS

# Define default arguments
# This can be overridden with:
# --build-type MinSizeRel
# --build-type Debug
BUILD_TYPE=Release

# Parse arguments
while [ $# -gt 0 ]; do
  case $1 in
    --build-type) BUILD_TYPE="$2"; shift ;;
    *) echo "ERROR: Unknown parameter: $1" >&2; exit 1 ;;
  esac
  shift
done

# Common compiler flags
export CFLAGS="-fno-rtti -fno-exceptions -msimd128 -DCORRADE_NO_ASSERT"
export CXXFLAGS="$CFLAGS"

# Ensure reproducible builds
# https://reproducible-builds.org/docs/source-date-epoch/
SOURCE_DATE_EPOCH="$(git -c safe.directory=$SOURCE_DIR log -1 --pretty=%ct)" && \
  export SOURCE_DATE_EPOCH

echo "============================================="
echo "Environment"
echo "============================================="
emcc --version
node --version

echo "============================================="
echo "Compiling playground"
echo "============================================="
(
  mkdir -p $DEPS/playground
  cd $DEPS/playground
  emcmake cmake $SOURCE_DIR -Wno-dev -DCMAKE_BUILD_TYPE=$BUILD_TYPE -DCMAKE_INSTALL_PREFIX=$SOURCE_DIR
  cmake --build . -- -j$(nproc)
  cmake --install . --component playground
)
