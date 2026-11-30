#!/usr/bin/env bash
# Verify patching and safe reuse when the extracted source is inside a Git repo.
# Pass the verified upstream tarball, or use the hako cache from the README.
set -Eeuo pipefail

SCRIPT_NAME=${0##*/}
REPO_ROOT=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd -P)
readonly SCRIPT_NAME REPO_ROOT
readonly INSTALLER="$REPO_ROOT/live2d-cubism/install-psd2live.sh"
readonly DEFAULT_ARCHIVE="$REPO_ROOT/.devhome/downloads/psd2live-v3.8.4.tar.gz"
test_root=''

usage() {
    printf 'Usage: %s [verified-source-tarball]\n' "$SCRIPT_NAME" >&2
}

cleanup() {
    local status=$?
    if [[ -z $test_root || ! -d $test_root ]]; then
        return "$status"
    fi
    if ((status != 0)); then
        printf '[test-installer] failed; logs retained in %s\n' "$test_root" >&2
        return "$status"
    fi
    rm -rf -- "$test_root"
}
trap cleanup EXIT

require_command() {
    command -v "$1" >/dev/null 2>&1 || {
        printf '[test-installer] missing command: %s\n' "$1" >&2
        return 127
    }
}

main() {
    local archive=${1:-$DEFAULT_ARCHIVE}
    local outer dest source_dir

    if [[ ${1:-} == --help || ${1:-} == -h ]]; then
        usage
        return 0
    fi
    if [[ $# -gt 1 || ! -f $archive ]]; then
        usage
        printf '[test-installer] verified source tarball not found: %s\n' "$archive" >&2
        return 2
    fi
    require_command git
    require_command tar
    require_command grep
    require_command mktemp

    test_root=$(mktemp -d "${TMPDIR:-/tmp}/vlaina-installer-test.XXXXXXXXXX")
    outer="$test_root/outer"
    dest="$outer/.devhome/sources"
    source_dir="$dest/psd2live-3.8.4"
    git init -q "$outer"
    mkdir -p "$outer/.devhome/tmp"

    TMPDIR="$outer/.devhome/tmp" "$INSTALLER" --archive "$archive" --dest "$dest" >"$test_root/install.log" 2>&1
    grep -Fq 'SidecarKind.Motion, SidecarKind.Physics' "$source_dir/umamo/src/main/kotlin/org/umamo/interop/moc3/Moc3Sidecars.kt"
    test -f "$source_dir/targets/cubism/src/test/kotlin/io/github/psd2live/targets/cubism/Cubism3JsonNormalizeTest.kt"
    printf 'preserve\n' >"$source_dir/local-note"
    "$INSTALLER" --reuse-existing --archive "$archive" --dest "$dest" >"$test_root/reuse.log" 2>&1
    [[ $(cat "$source_dir/local-note") == preserve ]]

    mkdir -p "$outer/.devhome/unpatched"
    tar -xzf "$archive" -C "$outer/.devhome/unpatched"
    if "$INSTALLER" --reuse-existing --archive "$archive" --dest "$outer/.devhome/unpatched" >"$test_root/reject.log" 2>&1; then
        printf '[test-installer] unpatched source was incorrectly accepted\n' >&2
        return 1
    fi
    grep -Fq 'expected patch is not present' "$test_root/reject.log"
    TMPDIR="$outer/.devhome/tmp" "$INSTALLER" --check-only --archive "$archive" >"$test_root/check.log" 2>&1
    printf '%s\n' 'Installer integration checks passed inside a nested Git workspace.'
}

main "$@"
