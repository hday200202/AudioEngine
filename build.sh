#!/usr/bin/env bash
# Usage: ./build.sh [release | debug | rdbi]   (default: debug)
set -euo pipefail

mode="${1:-debug}"
case "${mode,,}" in
    release) build_type="Release" ;;
    debug)   build_type="Debug" ;;
    rdbi)    build_type="RelWithDebInfo" ;;
    *)
        echo "Usage: $0 [release | debug | rdbi]" >&2
        exit 1
        ;;
esac

root="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
build_dir="$root/build/${mode,,}"

generator=()
if command -v ninja >/dev/null 2>&1; then
    generator=(-G Ninja)
fi

# Colours only when writing to a terminal, so redirected logs stay clean.
red="" green="" reset=""
if [ -t 1 ]; then
    red=$'\033[1;31m' green=$'\033[1;32m' reset=$'\033[0m'
    # Ninja strips colour codes when it can't tell it's on a terminal
    # (e.g. Git Bash / MSYS2 mintty); this tells it to keep them.
    export CLICOLOR_FORCE=1
fi

if cmake -S "$root" -B "$build_dir" "${generator[@]}" \
        -DCMAKE_BUILD_TYPE="$build_type" \
        -DCMAKE_RUNTIME_OUTPUT_DIRECTORY="$root/bin" \
    && cmake --build "$build_dir" --config "$build_type" --parallel
then
    echo "${green}Built $build_type -> $root/bin${reset}"
else
    echo "${red}Build failed ($build_type)${reset}" >&2
    exit 1
fi
