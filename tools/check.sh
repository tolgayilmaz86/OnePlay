#!/usr/bin/env bash
# The checks to pass before a commit or a pull request, in order:
#   1. tools/format.sh --check       the sources are formatted, and OnePlayLib calls no Log::Fatal
#   2. configure and build a preset  with ONEPLAY_WARNINGS_AS_ERRORS=ON, so a warning fails
#   3. ctest --preset <preset>       the unit tests and the compile-fail tests
#   4. linux-gcc14-cxx23             on Linux with g++-14: build and test again with Core::Result on
#                                    C++23 std::expected, which proves the move to C++23 is only an alias
#   5. tools/tidy.sh --changed-only  clang-tidy on the .cpp files you changed
#
#   tools/check.sh                   use the debug preset on Windows, linux-gcc-debug elsewhere
#   tools/check.sh --preset <name>   use another preset, e.g. linux-gcc-asan or debug-asan
#   tools/check.sh --no-cxx23        skip step 4
#   tools/check.sh --no-tidy         skip step 5
#   tools/check.sh --tidy-gate       make step 5 fail on any clang-tidy finding
#
# Runs from Git Bash on Windows and from bash on Linux. On Windows the MSVC environment is set up
# with vcvars64.bat when cl is not on the PATH; set VCVARS to its path if it is not found.
set -euo pipefail

preset=
tidy=true
tidyGate=false
cxx23=true
while (($#)); do
    case "$1" in
        --preset) shift; preset=$1 ;;
        --no-tidy) tidy=false ;;
        --no-cxx23) cxx23=false ;;
        --tidy-gate) tidyGate=true ;;
        *) echo >&2 "unknown option: $1"; exit 2 ;;
    esac
    shift
done

cd "$(git -C "$(dirname "$0")" rev-parse --show-toplevel)"

windows=false
[[ "$(uname -s)" == MINGW* || "$(uname -s)" == MSYS* ]] && windows=true
if [[ -z "$preset" ]]; then
    $windows && preset=debug || preset=linux-gcc-debug
fi

# Runs a command in the MSVC environment on Windows (unless cl is already on the PATH).
run() {
    if $windows && ! command -v cl >/dev/null; then
        local vcvars=${VCVARS:-}
        if [[ -z "$vcvars" ]]; then
            for edition in BuildTools Community Professional Enterprise; do
                for root in "/c/Program Files (x86)/Microsoft Visual Studio/2022" "/c/Program Files/Microsoft Visual Studio/2022"; do
                    if [[ -f "$root/$edition/VC/Auxiliary/Build/vcvars64.bat" ]]; then
                        vcvars="$root/$edition/VC/Auxiliary/Build/vcvars64.bat"
                        break 2
                    fi
                done
            done
        fi
        if [[ -z "$vcvars" ]]; then
            echo >&2 "vcvars64.bat not found; run from a Visual Studio prompt or set VCVARS"
            exit 1
        fi
        # A batch file, because Git Bash cannot pass quotes through to cmd /c intact.
        local batch
        batch=$(mktemp --suffix=.bat)
        printf '@call "%s" >nul\r\n@%s\r\n' "$(cygpath -w "$vcvars")" "$*" >"$batch"
        local status=0
        cmd //c "$(cygpath -w "$batch")" || status=$?
        rm -f "$batch"
        return $status
    else
        "$@"
    fi
}

step() { printf '\n==== %s\n' "$*"; }

step "format"
tools/format.sh --check

# The engine returns its errors (Core::Result) and leaves ending the program to the game.
step "no Log::Fatal in the engine"
if grep -rn --include='*.cpp' --include='*.h' 'Log::Fatal(' OnePlayLib; then
    echo >&2 "OnePlayLib must not end the program: log with Log::Error and return the error instead."
    exit 1
fi

step "build $preset (warnings are errors)"
run cmake --preset "$preset" -DONEPLAY_WARNINGS_AS_ERRORS=ON >/dev/null
run cmake --build --preset "$preset"

step "tests"
run ctest --preset "$preset"

if $cxx23 && ! $windows && command -v g++-14 >/dev/null; then
    step "build and test linux-gcc14-cxx23 (Result on std::expected)"
    cmake --preset linux-gcc14-cxx23 -DONEPLAY_WARNINGS_AS_ERRORS=ON >/dev/null
    cmake --build --preset linux-gcc14-cxx23
    ctest --preset linux-gcc14-cxx23
fi

if $tidy; then
    step "clang-tidy on changed files"
    buildDir=build/$preset
    if $tidyGate; then
        tools/tidy.sh --changed-only --check --build "$buildDir"
    else
        tools/tidy.sh --changed-only --build "$buildDir" || true
    fi
fi

step "all checks passed"
