#!/usr/bin/env bash
set -euo pipefail

usage() {
    cat <<'EOF'
Usage:
  bash build.sh [--enable_profile] [--cmake-arg ARG]...

Options:
  --enable_profile   Build with graph profiling compiled in
  --cmake-arg ARG    Forward one argument to CMake, for example -DOPTION=VALUE
EOF
}

profile=0
cmake_extra_args=()
while [[ $# -gt 0 ]]; do
    case "$1" in
    --enable_profile)
        profile=1
        shift
        ;;
    --cmake-arg)
        if [[ $# -lt 2 ]]; then
            echo "--cmake-arg requires a value"
            exit 2
        fi
        cmake_extra_args+=("$2")
        shift 2
        ;;
    -h | --help)
        usage
        exit 0
        ;;
    *)
        echo "Unknown arg: $1"
        usage
        exit 2
        ;;
    esac
done

mkdir -p build
cd build

cmake_args=(
    ..
    -DCMAKE_BUILD_TYPE=Release
    -DCMAKE_INSTALL_PREFIX=../install
)
if [[ "$profile" -eq 1 ]]; then
    cmake_args+=(-DGRYFLUX_ENABLE_PROFILING=ON)
fi
cmake_args+=("${cmake_extra_args[@]}")
cmake "${cmake_args[@]}"

make install -j"$(nproc)"

cd ..
