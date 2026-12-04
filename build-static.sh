#!/usr/bin/env bash
# Build a portable wxDEdit for Linux: ICU (with its data), wxWidgets and libstdc++
# are linked statically, so the binary does not depend on the libicu version of
# the distribution.
#
# Usage (in the wxDEdit source tree):
#     ./build-static.sh
#
# Environment variables:
#     WORK    working directory (default: $HOME/wxdedit-build)
#     JOBS    parallel jobs (default: nproc)
#
# Linked dynamically: glibc, libgcc_s, GTK3 and its dependencies, X11, libcurl
# (stable ABIs available on every distribution).
#   Do not add -static-libgcc: glibc unwinds finishing wxThreads with the system
#   libgcc_s; mixing it with a statically linked unwinder aborts randomly.
#
# Build tools (Debian/Ubuntu; use the matching -devel packages on Fedora):
#   sudo apt install build-essential autoconf automake libtool pkg-config \
#        libgtk-3-dev libcurl4-openssl-dev libboost-dev gettext curl
set -euo pipefail

SRC=$(cd "$(dirname "$0")" && pwd)
VERSION=$(sed -n 's/^AC_INIT(\[wxdedit\], \[\([^]]*\)\].*/\1/p' "$SRC/configure.ac")

ICU_VER=76-1          # GitHub release tag: release-76-1
ICU_TGZ=icu4c-76_1-src.tgz
WX_VER=3.2.6
JOBS=${JOBS:-$(nproc)}

WORK=${WORK:-$HOME/wxdedit-build}
PREFIX=$WORK/deps     # static libraries, nothing is installed into the system
PKG=$WORK/wxdedit-$VERSION-linux-$(uname -m)
mkdir -p "$WORK" "$PREFIX"
cd "$WORK"

# --- 1. sources of the dependencies ---
[ -f "$ICU_TGZ" ] || curl -LO "https://github.com/unicode-org/icu/releases/download/release-$ICU_VER/$ICU_TGZ"
[ -f "wxWidgets-$WX_VER.tar.bz2" ] || curl -LO "https://github.com/wxWidgets/wxWidgets/releases/download/v$WX_VER/wxWidgets-$WX_VER.tar.bz2"

# --- 2. static ICU, data packaged into libicudata.a (no .dat file at run time) ---
if [ ! -f "$PREFIX/lib/libicuuc.a" ]; then
  rm -rf icu && tar xzf "$ICU_TGZ"
  ( cd icu/source
    CFLAGS="-O2 -fPIC" CXXFLAGS="-O2 -fPIC" ./configure --prefix="$PREFIX" \
        --enable-static --disable-shared --with-data-packaging=static \
        --disable-tests --disable-samples --disable-extras
    make -j"$JOBS" && make install )
fi

# --- 3. static wxWidgets (GTK3) ---
if [ ! -x "$PREFIX/bin/wx-config" ]; then
  rm -rf "wxWidgets-$WX_VER" && tar xjf "wxWidgets-$WX_VER.tar.bz2"
  ( mkdir -p "wxWidgets-$WX_VER/build-static" && cd "wxWidgets-$WX_VER/build-static"
    ../configure --prefix="$PREFIX" --disable-shared --enable-unicode --with-gtk=3 \
        --with-libpng=builtin --with-libjpeg=builtin --with-libtiff=builtin \
        --with-zlib=builtin --with-expat=builtin --with-regex=builtin \
        --without-libnotify --without-opengl --without-gtkprint --without-libmspack \
        --without-sdl --disable-webview --disable-mediactrl --disable-sys-libs --disable-tests
    make -j"$JOBS" && make install )
fi

# --- 4. wxDEdit (out-of-tree build) ---
# git checkouts do not keep timestamps; make sure the generated autotools files
# look newer than their sources so that make does not try to regenerate them
( cd "$SRC"
  touch aclocal.m4; sleep 1
  touch configure Makefile.in config.h.in syntax/Makefile.in
  # likewise for the translations: template, then .po, then .gmo (avoids msgmerge
  # rewriting the .po files of the source tree during the build)
  touch po/wxdedit.pot; sleep 1; touch po/*.po; sleep 1; touch po/*.gmo )

rm -rf build && mkdir build && cd build
"$SRC/configure" --with-wx-config="$PREFIX/bin/wx-config" \
    icu_CFLAGS="-I$PREFIX/include" \
    icu_LIBS="-L$PREFIX/lib -licui18n -licuuc -licudata -ldl -lpthread" \
    CXXFLAGS="-O2 -std=c++17" \
    LDFLAGS="-static-libstdc++"
make -j"$JOBS"

# --- 5. portable directory: syntax/ and locale/ next to the executable are used ---
rm -rf "$PKG" && mkdir -p "$PKG/syntax" "$PKG/icons"
cp wxdedit "$PKG/" && strip "$PKG/wxdedit"
cp "$SRC"/README.md "$SRC"/README.zh-TW.md "$SRC"/LICENSE "$SRC"/ChangeLog "$SRC"/wxdedit.desktop "$PKG/"
cp "$SRC"/syntax/*.syn "$SRC"/syntax/*.sch "$SRC"/syntax/*.list "$PKG/syntax/"
cp "$SRC"/images/48x48/wxdedit.png "$SRC"/images/scalable/wxdedit.svg "$PKG/icons/"
for po in "$SRC"/po/*.po; do
  l=$(basename "$po" .po)
  mkdir -p "$PKG/locale/$l/LC_MESSAGES"
  msgfmt -o "$PKG/locale/$l/LC_MESSAGES/wxdedit.mo" "$po"
done
tar -C "$WORK" -cJf "$PKG.tar.xz" "$(basename "$PKG")"

echo
echo "=== done: $PKG.tar.xz ==="
echo "--- dynamic dependencies on ICU / wx / libstdc++ (should print nothing) ---"
ldd "$PKG/wxdedit" | grep -E 'icu|wx_|stdc\+\+' || true
echo "--- minimum glibc version ---"
objdump -T "$PKG/wxdedit" | grep -oE 'GLIBC_[0-9.]+' | sort -Vu | tail -1
