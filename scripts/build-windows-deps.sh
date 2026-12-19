#!/bin/sh
# Build dependencies for Windows cross-compilation.

set -eu

ROOT="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"

# Configuration
CROSS_COMPILE="${CROSS_COMPILE:-x86_64-w64-mingw32-}"
HOST="${CROSS_COMPILE%-}"

PREFIX="${WINDOWS_DEPS:-$ROOT/win64-deps}"
BUILD_DIR="${DEPS_BUILD_DIR:-$ROOT/build/windows-deps}"

JOBS="${JOBS:-$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 1)}"

# Dependency versions and source archive checksums.
SDL_VERSION="${SDL_VERSION:-2.32.4}"
SDL_SHA256="${SDL_SHA256:-f15b478253e1ff6dac62257ded225ff4e7d0c5230204ac3450f1144ee806f934}"

FT_VERSION="${FT_VERSION:-2.15.0}"
FT_SHA256="${FT_SHA256:-93cd47eb719c325107f2d3cf087d06299e944c3b48a40b55537302304dea1dd5}"

FORCE="${FORCE:-0}"

mkdir -p "$PREFIX" "$BUILD_DIR"

PREFIX="$(cd "$PREFIX" && pwd)"
BUILD_DIR="$(cd "$BUILD_DIR" && pwd)"

# Cross-compilation environment
export CC="${CROSS_COMPILE}gcc"
export CXX="${CROSS_COMPILE}g++"
export AR="${CROSS_COMPILE}ar"
export RANLIB="${CROSS_COMPILE}ranlib"
export STRIP="${CROSS_COMPILE}strip"
export WINDRES="${CROSS_COMPILE}windres"

# Prevent pkg-config from finding native Linux libraries.
export PKG_CONFIG_PATH=""
export PKG_CONFIG_LIBDIR="$PREFIX/lib/pkgconfig"

# Check required tools.
for tool in "$CC" "$CXX" "$AR" "$RANLIB" "$STRIP" \
            "$WINDRES" make curl tar pkg-config sha256sum; do
    if ! command -v "$tool" >/dev/null 2>&1; then
        echo "Error: required tool not found: $tool" >&2
        exit 1
    fi
done

download()
{
    if [ ! -f "$2" ]; then
        echo "Downloading $2..."
        curl -fL --retry 3 -o "$2.tmp" "$1"

        if ! printf '%s  %s\n' "$3" "$2.tmp" | sha256sum -c -; then
            rm -f "$2.tmp"
            echo "Error: checksum verification failed for $2" >&2
            exit 1
        fi

        mv "$2.tmp" "$2"
    else
        echo "Verifying cached archive $2..."

        if ! printf '%s  %s\n' "$3" "$2" | sha256sum -c -; then
            echo "Error: checksum verification failed for $2" >&2
            echo "Remove the cached archive and try again." >&2
            exit 1
        fi
    fi
}

build_sdl()
{
    ARCHIVE="SDL2-$SDL_VERSION.tar.gz"
    SOURCE="SDL2-$SDL_VERSION"
    STAMP="$PREFIX/.sdl2-$HOST-$SDL_VERSION-$SDL_SHA256"

    if [ "$FORCE" != "1" ] &&
       [ -f "$STAMP" ] &&
       [ -f "$PREFIX/bin/SDL2.dll" ] &&
       [ -f "$PREFIX/lib/libSDL2.dll.a" ] &&
       [ -f "$PREFIX/lib/libSDL2.a" ]; then
        echo "SDL2 $SDL_VERSION already installed."
        return
    fi

    echo "Building SDL2 $SDL_VERSION..."

    rm -f "$STAMP"

	download \
		"https://github.com/libsdl-org/SDL/releases/download/release-$SDL_VERSION/$ARCHIVE" \
		"$ARCHIVE" \
		"$SDL_SHA256"

    rm -rf "$SOURCE"
    tar -xf "$ARCHIVE"

    (
        cd "$SOURCE"

        ./configure \
            --host="$HOST" \
            --prefix="$PREFIX" \
            --enable-static \
            --enable-shared

        make -j"$JOBS"
        make install
    )

    touch "$STAMP"
}

build_freetype()
{
    ARCHIVE="freetype-$FT_VERSION.tar.xz"
    SOURCE="freetype-$FT_VERSION"
    STAMP="$PREFIX/.freetype-$HOST-$FT_VERSION-$FT_SHA256"

    if [ "$FORCE" != "1" ] &&
       [ -f "$STAMP" ] &&
       [ -f "$PREFIX/lib/libfreetype.a" ]; then
        echo "FreeType $FT_VERSION already installed."
        return
    fi

    echo "Building FreeType $FT_VERSION..."

    rm -f "$STAMP"

	download \
		"https://download.savannah.gnu.org/releases/freetype/$ARCHIVE" \
		"$ARCHIVE" \
		"$FT_SHA256"

    rm -rf "$SOURCE"
    tar -xf "$ARCHIVE"

    (
        cd "$SOURCE"

        ./configure \
            --host="$HOST" \
            --prefix="$PREFIX" \
            --enable-static \
            --disable-shared \
            --without-zlib \
            --without-bzip2 \
            --without-png \
            --without-harfbuzz \
            --without-brotli

        make -j"$JOBS"
        make install
    )

    touch "$STAMP"
}

cd "$BUILD_DIR"

echo "Windows dependency build"
echo "  Target:    $HOST"
echo "  Prefix:    $PREFIX"
echo "  Build dir: $BUILD_DIR"
echo "  Jobs:      $JOBS"
echo "  SDL2:      $SDL_VERSION"
echo "  FreeType:  $FT_VERSION"
echo

build_sdl
build_freetype

echo
echo "Installed dependencies:"
pkg-config --modversion sdl2
pkg-config --modversion freetype2

echo
echo "Windows dependencies successfully installed."
echo "Installation directory: $PREFIX"
echo
echo "Build the engine using:"
echo "  make windows"