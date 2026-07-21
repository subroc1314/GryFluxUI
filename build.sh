#!/usr/bin/env bash
set -euo pipefail

usage() {
    cat <<'EOF'
Usage:
  bash build.sh [--enable_profile] [--rknn-root PATH]

Options:
  --enable_profile   Build with graph profiling compiled in
  --rknn-root PATH   Enable RKNN inference nodes using an RKNN SDK root
EOF
}

profile=0
rknn_root="${GRYFLUX_RKNN_ROOT:-}"
while [[ $# -gt 0 ]]; do
    case "$1" in
    --enable_profile)
        profile=1
        shift
        ;;
    --rknn-root)
        if [[ $# -lt 2 ]]; then
            echo "--rknn-root requires a path"
            exit 2
        fi
        rknn_root="$2"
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
    -DBUILD_TEST=OFF
    -DGRYFLUX_RKNN_ROOT:PATH="${rknn_root}"
)
if [[ "$profile" -eq 1 ]]; then
    cmake_args+=(-DGRYFLUX_ENABLE_PROFILING=ON)
fi
cmake "${cmake_args[@]}"

make install -j"$(nproc)"

cd ..
