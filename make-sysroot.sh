#!/usr/bin/env bash
# Make a sysroot for cross building the portable Linux wxDEdit with
# build-static.sh (e.g. arm64 / aarch64 on an x86_64 Debian or Ubuntu host).
#
# The .deb files of the target's GTK 3 and libcurl development packages and
# their dependencies are downloaded and extracted into SYSROOT; nothing is
# installed into the system. (Installing libgtk-3-dev:arm64 with apt would also
# install python3:arm64 in place of the host's python3.)
#
# Usage:
#     DEBARCH=arm64 SYSROOT=$HOME/sysroot-arm64 ./make-sysroot.sh
#
# Requirements:
#   sudo dpkg --add-architecture arm64
#   an apt source for arm64: Debian's archive has all architectures; on Ubuntu
#   add http://ports.ubuntu.com/ubuntu-ports/ with "Architectures: arm64" (and
#   "Architectures: amd64 i386" on the existing sources), then sudo apt update
#   sudo apt install g++-aarch64-linux-gnu libboost-dev
set -euo pipefail

DEBARCH=${DEBARCH:-arm64}
SYSROOT=${SYSROOT:-$HOME/sysroot-$DEBARCH}
DEBS=$SYSROOT.debs

# packages of the C library and the C++ runtime come from the cross toolchain;
# python, compilers' runtime and GPU drivers are not needed for linking
EXCLUDE='^(python3|libpython3|libc6|libc6-dev|linux-libc-dev|libcrypt-dev|libstdc\+\+6|libgcc-s1|gcc-[0-9]+-base|pkgconf|libllvm[0-9]+|mesa-|libgl1-mesa-dri)(:|$)'

# the full dependency list, as apt would install it (simulation only)
pkgs=$(apt-get install -s -qq "libgtk-3-dev:$DEBARCH" "libcurl4-openssl-dev:$DEBARCH" \
         | awk -v a="[$DEBARCH]" '/^Inst / && (index($0, a) || index($0, "[all]")) {print $2}' \
         | grep -vE "$EXCLUDE" || true)
# architecture independent packages that may already be installed on the host
pkgs="$pkgs x11proto-dev xtrans-dev"

mkdir -p "$DEBS" && chmod 777 "$DEBS"
( cd "$DEBS" && apt-get download $pkgs )

rm -rf "$SYSROOT" && mkdir -p "$SYSROOT"
for d in "$DEBS"/*.deb; do dpkg -x "$d" "$SYSROOT"; done

# boost (header only) and the .pc file of shared-mime-info (needed by gdk-pixbuf)
ln -sfn /usr/include/boost "$SYSROOT/usr/include/boost"
mkdir -p "$SYSROOT/usr/share/pkgconfig"
cp /usr/share/pkgconfig/shared-mime-info.pc "$SYSROOT/usr/share/pkgconfig/" 2>/dev/null || true

echo "=== $SYSROOT is ready ==="
