#!/bin/sh
# Usage: ./build.sh [release | debug | rdbi]   (default: debug)
set -eu

mode="$(printf '%s' "${1:-debug}" | tr '[:upper:]' '[:lower:]')"
case "$mode" in
    release) build_type="Release" ;;
    debug)   build_type="Debug" ;;
    rdbi)    build_type="RelWithDebInfo" ;;
    *)
        echo "Usage: $0 [release | debug | rdbi]" >&2
        exit 1
        ;;
esac

root="$(cd "$(dirname "$0")" && pwd)"
build_dir="$root/build/$mode"

# Keep the generator of an existing build directory. Windows can use this
# script through Git Bash or MSYS2; CMake otherwise chooses its native default.
set --
if [ ! -f "$build_dir/CMakeCache.txt" ] && command -v ninja >/dev/null 2>&1; then
    set -- -G Ninja
fi

# Colours only when writing to a terminal, so redirected logs stay clean.
red="" green="" reset=""
if [ -t 1 ]; then
    red="$(printf '\033[1;31m')" green="$(printf '\033[1;32m')" reset="$(printf '\033[0m')"
    # Ninja strips colour codes when it can't tell it's on a terminal
    # (e.g. Git Bash / MSYS2 mintty); this tells it to keep them.
    export CLICOLOR_FORCE=1
fi

if cmake -S "$root" -B "$build_dir" "$@" \
        -DCMAKE_BUILD_TYPE="$build_type" \
        '-DCMAKE_RUNTIME_OUTPUT_DIRECTORY=$<1:'"$root/bin"'>' \
    && cmake --build "$build_dir" --config "$build_type" --parallel
then
    echo "${green}Built $build_type -> $root/bin${reset}"
else
    echo "${red}Build failed ($build_type)${reset}" >&2
    exit 1
fi
