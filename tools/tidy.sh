#!/usr/bin/env bash
# Runs clang-tidy, with the checks in .clang-tidy, over the C++ sources of a configured build.
#
#   tools/tidy.sh                    check every source of the build (the engine, samples and tests)
#   tools/tidy.sh --changed-only     only the .cpp files modified, staged or added in the working tree
#   tools/tidy.sh --check            exit 1 if clang-tidy reports anything (for tools/check.sh)
#   tools/tidy.sh --build <folder>   the build to take compile_commands.json from; by default
#                                    build/debug, or build/linux-gcc-debug if that does not exist
#   tools/tidy.sh FILE...            only these files
#
# Runs from Git Bash on Windows and from bash on Linux. Set CLANG_TIDY to use a specific binary.
# clang-tidy cannot read the precompiled headers MSVC or GCC made, so it gets a copy of the
# compile commands without them, in build/tidy-db.
set -euo pipefail

changedOnly=false
check=false
buildDir=
files=()
while (($#)); do
    case "$1" in
        --changed-only) changedOnly=true ;;
        --check) check=true ;;
        --build) shift; buildDir=$1 ;;
        -*) echo >&2 "unknown option: $1"; exit 2 ;;
        *) files+=("$1") ;;
    esac
    shift
done

cd "$(git -C "$(dirname "$0")" rev-parse --show-toplevel)"

clangTidy=${CLANG_TIDY:-clang-tidy}
if ! command -v "$clangTidy" >/dev/null; then
    echo >&2 "clang-tidy not found; install LLVM 21 or set CLANG_TIDY"
    exit 1
fi
python=$(command -v python3 || command -v python || true)
if [[ -z "$python" ]]; then
    echo >&2 "tools/tidy.sh needs Python to prepare the compile commands"
    exit 1
fi

if [[ -z "$buildDir" ]]; then
    for candidate in build/debug build/linux-gcc-debug; do
        if [[ -f "$candidate/compile_commands.json" ]]; then
            buildDir=$candidate
            break
        fi
    done
fi
if [[ -z "$buildDir" || ! -f "$buildDir/compile_commands.json" ]]; then
    echo >&2 "No compile_commands.json: configure a build first, e.g. cmake --preset debug"
    exit 1
fi

# The compile commands without precompiled headers, and the list of sources they cover. The
# forced include of the PCH's header stays: it is an ordinary header that clang-tidy can read.
mkdir -p build/tidy-db
"$python" - "$buildDir/compile_commands.json" build/tidy-db <<'PYTHON'
import json, os, re, sys
source, target = sys.argv[1], sys.argv[2]
commands = json.load(open(source))
dropped = re.compile(r'^(/Yu|/Yc|/Fp|-Winvalid-pch)')
sources = []
for entry in commands:
    if "command" in entry:
        # MSVC and Ninja write one command string; keep it, less the PCH options.
        entry["command"] = " ".join(p for p in entry["command"].split(" ") if not dropped.match(p.strip('"')))
    if "arguments" in entry:
        entry["arguments"] = [a for a in entry["arguments"] if not dropped.match(a)]
    path = os.path.normpath(os.path.join(entry["directory"], entry["file"])).replace("\\", "/")
    # Not the compile-fail tests: their errors are on purpose.
    if (path.endswith(".cpp") and re.search(r"/(OnePlayLib|samples|tests|tools)/", path)
            and "/build/" not in path and "/compile-fail/" not in path):
        sources.append(path)
json.dump(commands, open(os.path.join(target, "compile_commands.json"), "w"), indent=1)
# newline: on Windows, text mode would end each line with CR LF, and bash would keep the CR.
open(os.path.join(target, "sources.txt"), "w", newline="\n").write("\n".join(sorted(set(sources))) + "\n")
PYTHON

if ((${#files[@]} == 0)); then
    mapfile -t files < build/tidy-db/sources.txt
    if $changedOnly; then
        mapfile -t changed < <({ git diff --name-only --diff-filter=d HEAD -- '*.cpp'
                                 git ls-files --others --exclude-standard -- '*.cpp'; } | sort -u)
        top=$(pwd -W 2>/dev/null || pwd)
        selected=()
        for file in "${files[@]}"; do
            for relative in "${changed[@]}"; do
                [[ "${file,,}" == "${top,,}/${relative,,}" ]] && selected+=("$file")
            done
        done
        files=("${selected[@]}")
    fi
fi

if ((${#files[@]} == 0)); then
    echo "No C++ sources to check."
    exit 0
fi

echo "clang-tidy: ${#files[@]} files, compile commands from $buildDir"
extra=()
$check && extra+=(--warnings-as-errors='*')
jobs=$(nproc 2>/dev/null || echo 4)
# One clang-tidy per file, several at a time; each prints its findings when it finishes a file.
printf '%s\n' "${files[@]}" | xargs -P "$jobs" -I{} "$clangTidy" --quiet -p build/tidy-db "${extra[@]}" {}
