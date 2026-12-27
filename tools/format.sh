#!/usr/bin/env bash
# Formats the tracked C++ sources with clang-format and the repository's .clang-format.
#
#   tools/format.sh                 format every tracked source in place
#   tools/format.sh --check         only report files that need formatting (exit 1 if any)
#   tools/format.sh --changed-only  limit to sources modified, staged or added in the working tree
#
# Runs from Git Bash on Windows and from bash on Linux. Set CLANG_FORMAT to use a specific binary.
# Different clang-format versions format differently, so the expected major version is checked.
set -euo pipefail

readonly kClangFormatMajor=21

mode=fix
changedOnly=false
for arg in "$@"; do
    case "$arg" in
        --check) mode=check ;;
        --changed-only) changedOnly=true ;;
        *) echo >&2 "unknown option: $arg"; exit 2 ;;
    esac
done

cd "$(git -C "$(dirname "$0")" rev-parse --show-toplevel)"

clangFormat=${CLANG_FORMAT:-clang-format}
if ! command -v "$clangFormat" >/dev/null; then
    echo >&2 "clang-format not found; install LLVM $kClangFormatMajor or set CLANG_FORMAT"
    exit 1
fi
version=$("$clangFormat" --version | sed -nE 's/.*version ([0-9]+)\..*/\1/p')
if [[ "$version" != "$kClangFormatMajor" ]]; then
    echo >&2 "warning: clang-format $version found, the sources are formatted with $kClangFormatMajor"
fi

readonly patterns=('*.cpp' '*.h' '*.hpp' '*.inl')
if $changedOnly; then
    mapfile -t files < <({ git diff --name-only --diff-filter=d HEAD -- "${patterns[@]}"
                           git ls-files --others --exclude-standard -- "${patterns[@]}"; } | sort -u)
else
    mapfile -t files < <(git ls-files -- "${patterns[@]}")
fi

if ((${#files[@]} == 0)); then
    echo "No C++ files to format."
    exit 0
fi

# xargs splits the list: Windows limits a command line to 32K characters.
if [[ "$mode" == check ]]; then
    if ! printf '%s\n' "${files[@]}" | xargs "$clangFormat" --dry-run --Werror; then
        echo >&2 "Some files need formatting; run tools/format.sh to fix them."
        exit 1
    fi
    echo "${#files[@]} files are formatted."
else
    printf '%s\n' "${files[@]}" | xargs "$clangFormat" -i
    echo "Formatted ${#files[@]} files."
fi
