#!/usr/bin/env bash
# Configure, build, test and optionally install the V2 projects.
set -euo pipefail
root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
config=Release; gui=ON; example=ON; tests=ON; jobs=4; standard=17
build_dir=; prefix=; generator=; extra=()
usage() { cat <<'HELP'
Usage: ./build.sh [options] [-- additional CMake arguments]
  --headless          Skip wxWidgets GUI
  --debug             Debug configuration
  --jobs N            Parallel jobs (default 4)
  --build-dir DIR     Build directory (default build-release or build-headless-release)
  --generator NAME    CMake generator
  --standard N        C++ standard (default 17; 20/23 also supported)
  --core-only         Skip bundled V2 plugins
  --no-tests          Skip test build and execution
  --install PREFIX    Install after successful build/tests
  --help              Show options
HELP
}
while (($#)); do
 case "$1" in
  --headless) gui=OFF; shift;; --debug) config=Debug; shift;;
  --core-only) example=OFF; shift;; --no-tests) tests=OFF; shift;;
  --jobs|--build-dir|--generator|--standard|--install)
    (($#>=2)) || { echo "Missing argument: $1" >&2; exit 2; }
    case "$1" in --jobs) jobs=$2;; --build-dir) build_dir=$2;; --generator) generator=$2;; --standard) standard=$2;; --install) prefix=$2;; esac; shift 2;;
  --help|-h) usage; exit 0;; --) shift; extra=("$@"); break;;
  *) echo "Unknown option: $1" >&2; usage; exit 2;;
 esac
done
[[ $jobs =~ ^[1-9][0-9]*$ ]] || { echo 'Jobs must be positive' >&2; exit 2; }
[[ $standard =~ ^(17|20|23)$ ]] || { echo 'Use C++17, 20 or 23' >&2; exit 2; }
command -v cmake >/dev/null || { echo 'CMake 3.21+ is required' >&2; exit 1; }
if [[ -z $build_dir ]]; then
 mode=; [[ $gui == ON ]] || mode=headless-
 build_dir="$root/build-${mode}${config,,}"
fi
mkdir -p "$build_dir/logs"
args=(-S "$root" -B "$build_dir" "-DCMAKE_BUILD_TYPE=$config" "-DCMAKE_CXX_STANDARD=$standard" "-DDODEV_BUILD_GUI=$gui" "-DDODEV_BUILD_EXAMPLE=$example" "-DDODEV_BUILD_TESTS=$tests" -DDODEV_WX_FETCH_PROGRESS=ON)
[[ -z $generator ]] || args+=(-G "$generator")
run() { local phase=$1; shift; printf '\n[%s] %s\n' "$phase" "$*"; "$@" 2>&1 | tee "$build_dir/logs/$phase.log"; }
run configure cmake "${args[@]}" "${extra[@]}"
run build cmake --build "$build_dir" --config "$config" --parallel "$jobs"
if [[ $tests == ON ]]; then run tests ctest --test-dir "$build_dir" -C "$config" --output-on-failure; fi
if [[ -n $prefix ]]; then run install cmake --install "$build_dir" --config "$config" --prefix "$prefix"; fi
printf '\nBuild successful. Logs: %s/logs\n' "$build_dir"
