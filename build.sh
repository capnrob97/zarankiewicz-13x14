#!/bin/sh
# Build enum_good_v4 against the SYSTEM nauty (no bundled .deb).
# Works on ARM64 and x86-64.  If system nauty is not installed, stop with:
#     sudo apt install libnauty-dev
set -e
cd "$(dirname "$0")"

ARCH=$(uname -m)
case "$ARCH" in
    aarch64|arm64)
        MULTILIB_DIR=aarch64-linux-gnu ;;
    x86_64|amd64)
        MULTILIB_DIR=x86_64-linux-gnu ;;
    *)
        echo "unsupported architecture: $ARCH" >&2
        exit 1 ;;
esac

# Locate the system nauty header and static library.
HDR=""
for d in /usr/include/nauty \
         /usr/include/$MULTILIB_DIR/nauty \
         /usr/local/include/nauty; do
    if [ -f "$d/nauty.h" ]; then HDR=$d; break; fi
done
LIBDIR=""
for d in /usr/lib/$MULTILIB_DIR \
         /usr/lib \
         /usr/local/lib; do
    if [ -f "$d/libnauty.a" ]; then LIBDIR=$d; break; fi
done

if [ -z "$HDR" ] || [ -z "$LIBDIR" ]; then
    echo "system nauty not found: no nauty.h under /usr/include, /usr/include/$MULTILIB_DIR or /usr/local/include; no libnauty.a under /usr/lib/$MULTILIB_DIR, /usr/lib or /usr/local/lib" >&2
    echo "sudo apt install libnauty-dev" >&2
    exit 1
fi

g++ -O2 -std=c++17 -Wall \
    -I"$HDR" -I"${HDR%/nauty}" \
    enum_good_v4.cpp "$LIBDIR/libnauty.a" \
    -o enum_good_v4

echo "built: $(pwd)/enum_good_v4 (system nauty from $LIBDIR)"
