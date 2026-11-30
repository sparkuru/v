#!/usr/bin/env bash
# Fetch PSD2Live v3.8.4 from upstream, verify it, apply the local patch, and
# optionally build the app image. Persistent outputs use --dest, the download
# cache, and --runtime-out; patch checks use a temporary directory.
set -Eeuo pipefail

SCRIPT_NAME=$(basename "$0")
readonly SCRIPT_NAME
SCRIPT_DIR=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
readonly SCRIPT_DIR
readonly UPSTREAM_URL="https://github.com/tsunehimatoi/psd2live"
readonly UPSTREAM_TAG="v3.8.4"
readonly TARBALL_NAME="psd2live-v3.8.4.tar.gz"
readonly TARBALL_URL="${UPSTREAM_URL}/archive/refs/tags/${UPSTREAM_TAG}.tar.gz"
readonly TARBALL_SHA256="3427eb7ea7f0b93ba6388f9cb2d6cfb20c48b6b34355a6a0a5e7b02a07578b9b"
readonly SOURCE_DIR_NAME="psd2live-3.8.4"
readonly PATCH_FILE="${SCRIPT_DIR}/patches/psd2live-3.8.4-local.patch"
readonly REQUIRED_JAVA_MAJOR=21

DEFAULT_DEST="${SCRIPT_DIR}/sources"
DEFAULT_CACHE="${SCRIPT_DIR}/cache"
DEFAULT_RUNTIME_OUT="${SCRIPT_DIR}/runtime-patched"

archive_path=""
dest_dir="$DEFAULT_DEST"
cache_dir="$DEFAULT_CACHE"
runtime_out="$DEFAULT_RUNTIME_OUT"
check_only=false
build_image=false
run_tests=false
allow_non_jbr=false
force=false
reuse_existing=false

work_tmp=""

cleanup() {
    if [[ -n ${work_tmp:-} && -d $work_tmp ]]; then
        rm -rf -- "$work_tmp"
    fi
    return 0
}

trap cleanup EXIT

readonly STYLE_RESET=$'\033[0m'
readonly STYLE_TITLE=$'\033[1;36m'
readonly STYLE_EXAMPLE=$'\033[0;37m'
readonly STYLE_SUCCESS=$'\033[0;32m'
readonly STYLE_WARNING=$'\033[1;33m'
readonly STYLE_ERROR=$'\033[1;31m'

color_text() {
    local style=$1
    local text=$2
    if [[ -n "${NO_COLOR:-}" || ! -t 1 ]]; then
        printf '%s' "$text"
        return 0
    fi
    printf '%s%s%s' "$style" "$text" "$STYLE_RESET"
}

info() {
    printf '%s\n' "$(color_text "$STYLE_SUCCESS" "$*")"
}

warn() {
    printf '%s\n' "$(color_text "$STYLE_WARNING" "Warning: $*")" >&2
}

die() {
    printf '%s\n' "$(color_text "$STYLE_ERROR" "Error: $*")" >&2
    exit 1
}

usage() {
    cat >&2 <<EOF
$(color_text "$STYLE_TITLE" "Usage") ${SCRIPT_NAME} [options]

Downloads PSD2Live ${UPSTREAM_TAG} source, checks its SHA-256, extracts it,
applies patches/$(basename "$PATCH_FILE"), and can build the app image.

$(color_text "$STYLE_TITLE" "Options")
  --archive PATH   Use a local source tarball instead of downloading it
  --dest DIR       Extract under DIR (default: ${DEFAULT_DEST})
  --cache DIR      Keep downloads in DIR (default: ${DEFAULT_CACHE})
  --runtime-out DIR
                   Copy the built app image to DIR (default: ${DEFAULT_RUNTIME_OUT})
  --check-only     Verify the archive and the patch in a temporary directory,
                   then exit without writing --dest
  --build          Build the app image with ./gradlew createDistributable
                   (needs JDK ${REQUIRED_JAVA_MAJOR}, ideally JetBrains Runtime)
  --allow-non-jbr  Pass -Ppsd2live.allowNonJbr=true when building
  --test           Run the patched modules' tests before exiting
  --reuse-existing Reuse an existing source tree if the patch is present;
                   other local changes are not checked
  --force          Replace an existing extracted source tree or runtime output
  -h, --help       Show this message

$(color_text "$STYLE_TITLE" "Examples")
  ${SCRIPT_NAME} --check-only
  ${SCRIPT_NAME} --archive ~/download/${TARBALL_NAME}
  ${SCRIPT_NAME} --build --test
EOF
}

require_command() {
    command -v "$1" >/dev/null 2>&1 || die "required command not found: $1"
}

sha256_of() {
    if command -v sha256sum >/dev/null 2>&1; then
        sha256sum -- "$1" | awk '{print $1}'
    elif command -v shasum >/dev/null 2>&1; then
        shasum -a 256 -- "$1" | awk '{print $1}'
    else
        die "neither sha256sum nor shasum is available"
    fi
}

strip_trailing_slash() {
    local path=$1
    while [[ $path == */ && $path != "/" ]]; do
        path=${path%/}
    done
    printf '%s\n' "$path"
}

java_major() {
    java -version 2>&1 | awk -F'"' '/version/ {split($2, parts, "."); print parts[1]; exit}'
}

remove_tree() {
    local path=$1
    [[ -n $path && $path != "/" && $path != "." && $path != ".." ]] || die "refusing to delete unexpected path: ${path}"
    [[ $path != "$SCRIPT_DIR" && $path != "$(dirname "$SCRIPT_DIR")" ]] || die "refusing to delete ${path}"
    rm -rf -- "$path"
}

fetch_archive() {
    if [[ -n $archive_path ]]; then
        [[ -f $archive_path ]] || die "archive not found: $archive_path"
        printf '%s\n' "$archive_path"
        return 0
    fi

    local cached="${cache_dir}/${TARBALL_NAME}"
    if [[ -f $cached ]] && [[ $(sha256_of "$cached") == "$TARBALL_SHA256" ]]; then
        info "Using cached $(basename "$cached")" >&2
        printf '%s\n' "$cached"
        return 0
    fi

    require_command curl
    mkdir -p -- "$cache_dir"
    local partial="${cached}.part"
    info "Downloading ${TARBALL_URL}" >&2
    curl -fL --retry 3 --retry-delay 2 -o "$partial" "$TARBALL_URL"
    [[ $(sha256_of "$partial") == "$TARBALL_SHA256" ]] || {
        rm -f -- "$partial"
        die "downloaded archive does not match the expected SHA-256"
    }
    mv -- "$partial" "$cached"
    printf '%s\n' "$cached"
}

verify_archive() {
    local archive=$1
    local actual
    actual=$(sha256_of "$archive")
    [[ $actual == "$TARBALL_SHA256" ]] || die "SHA-256 mismatch for ${archive}: ${actual}"
    info "Archive SHA-256 matches ${TARBALL_SHA256:0:16}..."
}

extract_archive() {
    local archive=$1
    local dest=$2
    mkdir -p -- "$dest"
    tar -xzf "$archive" -C "$dest"
    [[ -d "${dest}/${SOURCE_DIR_NAME}" ]] || die "archive did not contain ${SOURCE_DIR_NAME}"
}

source_git_apply() {
    local source_dir=$1
    local source_parent
    shift

    source_parent=$(cd -- "$source_dir/.." && pwd -P)
    [[ $source_parent != *:* ]] || die "cannot isolate Git discovery for a path containing ':'"
    # The extracted tree can sit inside this repository; discovery there silently skips the patch.
    (
        unset GIT_DIR GIT_WORK_TREE GIT_INDEX_FILE GIT_COMMON_DIR
        export GIT_CEILING_DIRECTORIES="$source_parent"
        git -C "$source_dir" apply "$@"
    )
}

check_patch() {
    local source_dir=$1
    source_git_apply "$source_dir" --check -p1 "$PATCH_FILE"
    info "Patch applies cleanly to $(basename "$source_dir")"
}

apply_patch() {
    local source_dir=$1
    source_git_apply "$source_dir" -p1 "$PATCH_FILE"
    info "Applied $(basename "$PATCH_FILE")"
    grep '^diff --git' "$PATCH_FILE" | sed 's#^diff --git a/[^ ]* b/#  #'
}

run_module_tests() {
    local source_dir=$1
    (cd -- "$source_dir" && ./gradlew --no-daemon :umamo:test :targets:cubism:test)
    info "Patched module tests passed"
}

build_app_image() {
    local source_dir=$1
    require_command java
    local major
    major=$(java_major)
    [[ -n $major ]] || die "could not determine the Java version"
    ((major >= REQUIRED_JAVA_MAJOR)) || die "JDK ${REQUIRED_JAVA_MAJOR}+ is required, found ${major}"

    local gradle_args=(--no-daemon)
    if [[ $allow_non_jbr == true ]]; then
        gradle_args+=(-Ppsd2live.allowNonJbr=true)
    fi
    (cd -- "$source_dir" && ./gradlew "${gradle_args[@]}" createDistributable) >&2

    local image_dir="${source_dir}/build/compose/binaries/main/app/PSD2Live"
    [[ -d "${image_dir}/bin" ]] || die "app image not found: ${image_dir}"
    printf '%s\n' "$image_dir"
}

copy_runtime() {
    local image_dir=$1
    if [[ -d $runtime_out ]]; then
        [[ $force == true ]] || die "refusing to overwrite ${runtime_out} (use --force)"
        remove_tree "$runtime_out"
    fi
    mkdir -p -- "$runtime_out"
    cp -a -- "${image_dir}/." "$runtime_out/"
    info "App image copied to ${runtime_out}"
}

main() {
    while [[ $# -gt 0 ]]; do
        case "$1" in
            --archive)
                [[ $# -ge 2 ]] || die "--archive needs a path"
                archive_path=$2
                shift 2
                ;;
            --dest)
                [[ $# -ge 2 ]] || die "--dest needs a path"
                dest_dir=$2
                shift 2
                ;;
            --cache)
                [[ $# -ge 2 ]] || die "--cache needs a path"
                cache_dir=$2
                shift 2
                ;;
            --runtime-out)
                [[ $# -ge 2 ]] || die "--runtime-out needs a path"
                runtime_out=$2
                shift 2
                ;;
            --check-only)
                check_only=true
                shift
                ;;
            --build)
                build_image=true
                shift
                ;;
            --test)
                run_tests=true
                shift
                ;;
            --allow-non-jbr)
                allow_non_jbr=true
                shift
                ;;
            --reuse-existing)
                reuse_existing=true
                shift
                ;;
            --force)
                force=true
                shift
                ;;
            --help | -h)
                usage
                exit 0
                ;;
            --)
                shift
                break
                ;;
            -*)
                die "unknown option: $1"
                ;;
            *)
                die "unexpected argument: $1"
                ;;
        esac
    done

    if [[ $check_only == true && ($build_image == true || $run_tests == true || $reuse_existing == true) ]]; then
        die "--check-only cannot be combined with --build, --test, or --reuse-existing"
    fi

    dest_dir=$(strip_trailing_slash "$dest_dir")
    cache_dir=$(strip_trailing_slash "$cache_dir")
    runtime_out=$(strip_trailing_slash "$runtime_out")
    [[ -n $dest_dir && -n $cache_dir && -n $runtime_out ]] || die "empty path argument"

    require_command git
    require_command tar
    [[ -f $PATCH_FILE ]] || die "patch not found: $PATCH_FILE"
    if [[ $run_tests == true || $build_image == true ]]; then
        require_command java
        if ! command -v javac >/dev/null 2>&1 && [[ ! -x ${JAVA_HOME:-}/bin/javac ]]; then
            warn "No javac found in PATH or JAVA_HOME; Gradle needs a JDK 21 toolchain."
        fi
    fi

    local archive source_dir
    archive=$(fetch_archive)
    verify_archive "$archive"

    if [[ $check_only == true ]]; then
        work_tmp=$(mktemp -d "${TMPDIR:-/tmp}/psd2live-check.XXXXXXXXXX")
        extract_archive "$archive" "$work_tmp"
        check_patch "${work_tmp}/${SOURCE_DIR_NAME}"
        info "Check passed; nothing was written to ${dest_dir}"
        return 0
    fi

    source_dir="${dest_dir}/${SOURCE_DIR_NAME}"
    if [[ -d $source_dir && $reuse_existing == true ]]; then
        source_git_apply "$source_dir" --reverse --check -p1 "$PATCH_FILE" ||
            die "cannot reuse ${source_dir}: the expected patch is not present cleanly"
        warn "Reusing ${source_dir}; unrelated local changes are not checked."
    else
        if [[ -e $source_dir || -L $source_dir ]]; then
            [[ -d $source_dir && $force == true ]] ||
                die "${source_dir} already exists (use --reuse-existing or --force)"
            remove_tree "$source_dir"
        fi
        extract_archive "$archive" "$dest_dir"
        check_patch "$source_dir"
        apply_patch "$source_dir"
    fi

    if [[ $run_tests == true ]]; then
        run_module_tests "$source_dir"
    fi

    if [[ $build_image == true ]]; then
        local image_dir
        image_dir=$(build_app_image "$source_dir")
        copy_runtime "$image_dir"
    fi

    info "Source tree: ${source_dir}"
    [[ $build_image == true ]] || printf '%s\n' "$(color_text "$STYLE_EXAMPLE" "To build later, run ./gradlew createDistributable from ${source_dir}")"
}

main "$@"
