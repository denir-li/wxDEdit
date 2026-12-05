#!/usr/bin/env bash
# Cross-compile a portable wxDEdit for Windows (x86_64) on Linux with MinGW-w64.
# ICU (with its data), wxWidgets (MSW), libcurl (Schannel), libstdc++ and
# winpthread are linked statically: the result is a single wxdedit.exe plus
# the syntax/ and locale/ folders, packed into a .zip.
#
# Usage (in the wxDEdit source tree):
#     ./build-windows.sh
#
# Environment variables:
#     WORK              working directory (default: $HOME/wxdedit-win-build)
#     JOBS              parallel jobs (default: nproc)
#     ICU_NATIVE_BUILD  an existing native (Linux) ICU build tree of the same
#                       version, e.g. the one of build-static.sh
#                       ($HOME/wxdedit-build/icu/source); built if not given
#
# Build tools (Debian/Ubuntu):
#   sudo apt install build-essential mingw-w64 g++-mingw-w64-x86-64-posix \
#        gcc-mingw-w64-x86-64-posix libboost-dev gettext curl zip
#   sudo update-alternatives --set x86_64-w64-mingw32-g++ /usr/bin/x86_64-w64-mingw32-g++-posix
#   sudo update-alternatives --set x86_64-w64-mingw32-gcc /usr/bin/x86_64-w64-mingw32-gcc-posix
# Optional, to try the result: sudo apt install wine64
set -euo pipefail

SRC=$(cd "$(dirname "$0")" && pwd)
VERSION=$(sed -n 's/^AC_INIT(\[wxdedit\], \[\([^]]*\)\].*/\1/p' "$SRC/configure.ac")
HOST=x86_64-w64-mingw32

ICU_VER=76-1
ICU_TGZ=icu4c-76_1-src.tgz
ICU_MAJOR=76
# wxWidgets 3.3 is needed for the dark mode of the Windows user interface
WX_VER=3.3.4
CURL_VER=8.11.1
JOBS=${JOBS:-$(nproc)}

WORK=${WORK:-$HOME/wxdedit-win-build}
PREFIX=$WORK/deps
PKG=$WORK/wxdedit-$VERSION-windows-x86_64
mkdir -p "$WORK" "$PREFIX/include" "$PREFIX/lib"
cd "$WORK"

command -v $HOST-g++ >/dev/null || { echo "$HOST-g++ not found (install mingw-w64)"; exit 1; }
$HOST-g++ -v 2>&1 | grep -q 'Thread model: posix' || \
  echo "warning: $HOST-g++ is not the posix-threads variant (see the comments above)"

# --- 1. sources ---
[ -f "$ICU_TGZ" ] || curl -LO "https://github.com/unicode-org/icu/releases/download/release-$ICU_VER/$ICU_TGZ"
[ -f "wxWidgets-$WX_VER.tar.bz2" ] || curl -LO "https://github.com/wxWidgets/wxWidgets/releases/download/v$WX_VER/wxWidgets-$WX_VER.tar.bz2"
CURL_TAG=curl-${CURL_VER//./_}
[ -f "curl-$CURL_VER.tar.xz" ] || curl -LO "https://github.com/curl/curl/releases/download/$CURL_TAG/curl-$CURL_VER.tar.xz"

# --- 2. ICU ---
# cross-compiling ICU needs the tools of a native build of the same version
if [ -z "${ICU_NATIVE_BUILD:-}" ]; then
  ICU_NATIVE_BUILD=$WORK/icu-native/source
  if [ ! -x "$ICU_NATIVE_BUILD/bin/genccode" ]; then
    rm -rf icu-native && mkdir icu-native && tar xzf "$ICU_TGZ" -C icu-native --strip-components=1
    ( cd "$ICU_NATIVE_BUILD" && ./configure --disable-tests --disable-samples && make -j"$JOBS" )
  fi
fi

if [ ! -f "$PREFIX/lib/libsicuuc.a" ]; then
  rm -rf icu-win && mkdir icu-win && tar xzf "$ICU_TGZ" -C icu-win --strip-components=1
  ( cd icu-win/source
    ./configure --host=$HOST --prefix="$PREFIX" --with-cross-build="$ICU_NATIVE_BUILD" \
        --enable-static --disable-shared --with-data-packaging=static \
        --disable-tests --disable-samples --disable-extras --disable-tools \
        CFLAGS="-O2" CXXFLAGS="-O2" CPPFLAGS="-DU_STATIC_IMPLEMENTATION"
    make -j"$JOBS"
    # "make install" stops at the (disabled) data library; install the rest by hand
    make install || true
    cp lib/libsicuuc.a lib/libsicuin.a "$PREFIX/lib/" )
fi

# ICU data: convert the data file of the native build into a MinGW object
if [ ! -s "$PREFIX/lib/libsicudt.a" ] || [ "$(stat -c %s "$PREFIX/lib/libsicudt.a")" -lt 1000000 ]; then
  DAT=$(ls "$ICU_NATIVE_BUILD"/data/out/tmp/icudt${ICU_MAJOR}l.dat)
  rm -rf icudata && mkdir icudata
  LD_LIBRARY_PATH="$ICU_NATIVE_BUILD/lib" "$ICU_NATIVE_BUILD/bin/genccode" \
      -a gcc-mingw64 -e icudt$ICU_MAJOR -d icudata "$DAT"
  $HOST-gcc -c icudata/*.S -o icudata/icudt${ICU_MAJOR}_dat.o
  rm -f "$PREFIX/lib/libsicudt.a"
  $HOST-ar rcs "$PREFIX/lib/libsicudt.a" icudata/icudt${ICU_MAJOR}_dat.o
  rm -rf icudata
fi

# --- 3. wxWidgets (MSW) ---
# installed into a prefix of its own, so that WX_VER can be changed
WX_PREFIX=$PREFIX/wx-$WX_VER
if [ ! -x "$WX_PREFIX/bin/wx-config" ]; then
  rm -rf "wxWidgets-$WX_VER" && tar xjf "wxWidgets-$WX_VER.tar.bz2"
  ( mkdir -p "wxWidgets-$WX_VER/build-msw" && cd "wxWidgets-$WX_VER/build-msw"
    ../configure --host=$HOST --prefix="$WX_PREFIX" --disable-shared --with-msw \
        --with-libpng=builtin --with-libjpeg=builtin --with-libtiff=builtin \
        --with-zlib=builtin --with-expat=builtin --with-regex=builtin \
        --without-opengl --disable-webview --disable-mediactrl --disable-tests --without-libcurl
    make -j"$JOBS" && make install )
fi

# --- 4. libcurl (Schannel TLS from Windows, no OpenSSL) ---
if [ ! -f "$PREFIX/lib/libcurl.a" ]; then
  rm -rf "curl-$CURL_VER" && tar xJf "curl-$CURL_VER.tar.xz"
  ( cd "curl-$CURL_VER"
    ./configure --host=$HOST --prefix="$PREFIX" --disable-shared --enable-static --with-schannel \
        --without-libpsl --without-zlib --without-brotli --without-zstd --without-nghttp2 \
        --without-libidn2 --disable-ldap --disable-ldaps --disable-manual --disable-docs \
        --disable-rtsp --disable-dict --disable-telnet --disable-tftp --disable-pop3 \
        --disable-imap --disable-smtp --disable-gopher --disable-mqtt --disable-smb
    make -j"$JOBS" -C lib && make -C lib install && make -C include install )
fi

# boost is header-only for wxDEdit: use the headers of the build machine
[ -e "$PREFIX/include/boost" ] || ln -s /usr/include/boost "$PREFIX/include/boost"

# --- 5. wxDEdit ---
WXCONFIG="$WX_PREFIX/bin/wx-config"
CXXFLAGS="-O2 -std=c++17 $($WXCONFIG --cxxflags) -I$PREFIX/include \
  -DU_STATIC_IMPLEMENTATION -DCURL_STATICLIB -D_UNICODE -DUNICODE -D_SCL_SECURE_NO_WARNINGS \
  -Wno-deprecated-declarations"
LIBS="$($WXCONFIG --libs core,aui) -L$PREFIX/lib -lsicuin -lsicuuc -lsicudt \
  -lcurl -lbcrypt -lcrypt32 -lsecur32 -lws2_32 -liphlpapi -limm32"

OBJ=$WORK/obj
rm -rf "$OBJ" && mkdir -p "$OBJ"
# the list of sources of the Windows build (build/wxmedit.bkl)
SOURCES=$(grep -oE '\.\./src/[^<]+\.cpp' "$SRC/build/wxmedit.bkl" | sed 's|^\.\./||' | sort -u)

echo "compiling $(echo "$SOURCES" | wc -l) files ..."
echo "$SOURCES" | xargs -P "$JOBS" -I{} sh -c \
  'o="$0/$(echo {} | tr / _ | sed s/\\.cpp$/.o/)"; $1-g++ $2 -c "$3/{}" -o "$o" || exit 255' \
  "$OBJ" "$HOST" "$CXXFLAGS" "$SRC"

# resources: icons + manifest (common controls 6, per-monitor DPI awareness)
( cd "$SRC/src" && $HOST-windres $($WXCONFIG --rescomp | cut -d' ' -f2-) \
    -DwxUSE_DPI_AWARE_MANIFEST=2 -i wxmedit_app.rc -o "$OBJ/wxmedit_app_rc.o" )

$HOST-g++ -mwindows -static -s -o "$OBJ/wxdedit.exe" "$OBJ"/*.o $LIBS

# --- 6. portable folder + zip (settings are kept next to wxdedit.exe when writable) ---
rm -rf "$PKG" && mkdir -p "$PKG/syntax"
cp "$OBJ/wxdedit.exe" "$PKG/"
# Windows line endings for the text files
cp "$SRC/README.md" "$SRC/README.zh-TW.md" "$PKG/"
sed 's/\r*$/\r/' "$SRC/LICENSE"    > "$PKG/LICENSE.txt"
sed 's/\r*$/\r/' "$SRC/ChangeLog"  > "$PKG/ChangeLog.txt"
cp "$SRC"/syntax/*.syn "$SRC"/syntax/*.sch "$SRC"/syntax/*.list "$PKG/syntax/"
for po in "$SRC"/po/*.po; do
  l=$(basename "$po" .po)
  mkdir -p "$PKG/locale/$l/LC_MESSAGES"
  msgfmt -o "$PKG/locale/$l/LC_MESSAGES/wxdedit.mo" "$po"
done
rm -f "$PKG.zip" && ( cd "$WORK" && zip -qr "$PKG.zip" "$(basename "$PKG")" )

echo
echo "=== done: $PKG.zip ==="
echo "--- DLLs imported by wxdedit.exe (Windows system DLLs only) ---"
$HOST-objdump -p "$PKG/wxdedit.exe" | sed -n 's/^\s*DLL Name: //p' | sort -u | tr '\n' ' '; echo
