#!/usr/bin/env bash
# dev.sh - Run the PSD2Live headless MCP service through ./hako.
# Requires the runtime and source prepared by the command in README.md.
# MCP listens only on container loopback; no host port is published.
# Use ./dev.sh mcp for stdio, ./dev.sh operations to list tools, and
# ./dev.sh down to stop this project's service containers.
set -Eeuo pipefail

SCRIPT_NAME=${0##*/}
REPO_ROOT=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)
readonly SCRIPT_NAME REPO_ROOT
readonly PROJECT_LABEL="hako.repo=$REPO_ROOT"
readonly SCOPE_LABEL='hako.scope=dev.sh'
readonly SERVICE_LABEL='hako.service=mcp'
readonly RUNTIME="$REPO_ROOT/.devhome/runtime/bin/PSD2Live"
readonly PROXY="$REPO_ROOT/.devhome/sources/psd2live-3.8.4/tools/mcp_proxy.py"
readonly STATE_DIR="$REPO_ROOT/.devhome/mcp"
readonly SERVICE_LOG="$STATE_DIR/server.log"

MCP_CONTAINER_PORT=${MCP_CONTAINER_PORT:-23871}
service_pid=''
session_id=''

usage() {
    printf 'Usage: %s [start|down|status|mcp|operations|call OPERATION [JSON]]\n' "$SCRIPT_NAME" >&2
    printf 'MCP runs on container loopback without a published host port.\n' >&2
}

require_docker() {
    command -v docker >/dev/null 2>&1 || {
        printf '[dev.sh] docker is required\n' >&2
        return 127
    }
}

container_ids() {
    docker ps -q \
        --filter "label=$PROJECT_LABEL" \
        --filter "label=$SCOPE_LABEL" \
        --filter "label=$SERVICE_LABEL" "$@"
}

down_services() {
    local mode=${1:-verbose}
    local session=${2:-}
    local output
    local -a filters=() ids=()

    require_docker
    [[ -z $session ]] || filters+=(--filter "label=hako.session=$session")
    if ! output=$(container_ids "${filters[@]}"); then
        printf '[dev.sh] unable to query Docker containers\n' >&2
        return 1
    fi
    if [[ -z $output ]]; then
        [[ $mode == quiet ]] || printf '[dev.sh] no MCP service containers found\n' >&2
        return 0
    fi
    mapfile -t ids <<<"$output"
    printf '[dev.sh] stopping %s MCP service container(s)\n' "${#ids[@]}" >&2
    docker stop "${ids[@]}" >/dev/null
}

find_service() {
    local output
    local -a ids=()

    require_docker
    if ! output=$(container_ids); then
        printf '[dev.sh] unable to query Docker containers\n' >&2
        return 1
    fi
    if [[ -z $output ]]; then
        printf '[dev.sh] MCP service is not running; start it with ./dev.sh start\n' >&2
        return 1
    fi
    mapfile -t ids <<<"$output"
    if [[ ${#ids[@]} -ne 1 ]]; then
        printf '[dev.sh] expected one MCP service, found %s\n' "${#ids[@]}" >&2
        return 1
    fi
    printf '%s\n' "${ids[0]}"
}

cleanup() {
    local status=$?
    trap - EXIT INT TERM
    if [[ -n $session_id ]]; then
        down_services quiet "$session_id" || printf '[dev.sh] cleanup failed\n' >&2
    fi
    if [[ -n $service_pid ]] && kill -0 "$service_pid" 2>/dev/null; then
        kill "$service_pid" 2>/dev/null || :
        wait "$service_pid" 2>/dev/null || :
    fi
    return "$status"
}

start_service() {
    local status=0

    require_docker
    if [[ ! -x $RUNTIME || ! -f $PROXY ]]; then
        printf '[dev.sh] PSD2Live runtime or MCP proxy is missing; follow README.md first\n' >&2
        return 1
    fi
    if [[ ! $MCP_CONTAINER_PORT =~ ^[0-9]{1,5}$ ]] || ((10#$MCP_CONTAINER_PORT > 65535)); then
        printf '[dev.sh] MCP_CONTAINER_PORT must be a number from 0 to 65535\n' >&2
        return 2
    fi
    if [[ -L $REPO_ROOT/.devhome || -L $STATE_DIR || -L $SERVICE_LOG ]]; then
        printf '[dev.sh] refusing a symlink for the private MCP state or log\n' >&2
        return 1
    fi
    down_services quiet
    umask 077
    mkdir -p -- "$STATE_DIR/store"
    chmod 700 -- "$STATE_DIR"
    : >"$SERVICE_LOG"
    chmod 600 -- "$SERVICE_LOG"
    session_id="$(date +%s)-$$"

    trap cleanup EXIT
    trap 'exit 130' INT
    trap 'exit 143' TERM

    printf '[dev.sh] starting local-only MCP; use ./dev.sh status to check readiness\n' >&2
    # shellcheck disable=SC2016 # The container shell expands its positional argument.
    env HAKO_NETWORK=none HAKO_SCOPE=dev.sh HAKO_SERVICE=mcp HAKO_SESSION="$session_id" \
        "$REPO_ROOT/hako" sh -c \
        'exec /app/.devhome/runtime/bin/PSD2Live mcp --port "$1" --store /app/.devhome/mcp/store > /app/.devhome/mcp/server.log 2>&1' \
        psd2live-mcp "$MCP_CONTAINER_PORT" &
    service_pid=$!
    wait "$service_pid" || status=$?
    service_pid=''
    return "$status"
}

service_status() {
    local container
    container=$(find_service)
    docker exec "$container" sh -c '
        endpoint=$(sed -n "s/^endpoint //p" /app/.devhome/mcp/server.log | tail -n 1)
        if [ -z "$endpoint" ]; then
            printf "[dev.sh] service is starting; inspect the private log if it remains unavailable\n" >&2
            exit 1
        fi
        printf "MCP endpoint inside container: %s\n" "$endpoint"
        capabilities=$(sed -n "s/^capabilities //p" /app/.devhome/mcp/server.log | tail -n 1)
        if [ -n "$capabilities" ]; then printf "Capabilities: %s\n" "$capabilities"; fi
        printf "Host access: ./dev.sh mcp (stdio); no host port is published\n"
    '
}

run_proxy() {
    local mode=$1
    local container
    local -a input_flags=()
    shift

    [[ $mode != stdio ]] || input_flags+=(-i)
    container=$(find_service)
    docker exec "${input_flags[@]}" "$container" sh -c '
        log=/app/.devhome/mcp/server.log
        PSD2LIVE_MCP_ENDPOINT=$(sed -n "s/^endpoint //p" "$log" | tail -n 1)
        PSD2LIVE_MCP_TOKEN=$(sed -n "s/^token //p" "$log" | tail -n 1)
        if [ -z "$PSD2LIVE_MCP_ENDPOINT" ] || [ -z "$PSD2LIVE_MCP_TOKEN" ]; then
            printf "[dev.sh] MCP service is not ready\n" >&2
            exit 1
        fi
        export PSD2LIVE_MCP_ENDPOINT PSD2LIVE_MCP_TOKEN
        exec python3 /app/.devhome/sources/psd2live-3.8.4/tools/mcp_proxy.py "$@"
    ' psd2live-proxy "$@"
}

main() {
    local command=${1:-start}
    [[ $# -eq 0 ]] || shift

    case "$command" in
        start | up)
            [[ $# -eq 0 ]] || {
                usage
                return 2
            }
            start_service
            ;;
        down | stop)
            [[ $# -eq 0 ]] || {
                usage
                return 2
            }
            down_services
            ;;
        status)
            [[ $# -eq 0 ]] || {
                usage
                return 2
            }
            service_status
            ;;
        mcp)
            [[ $# -eq 0 ]] || {
                usage
                return 2
            }
            run_proxy stdio
            ;;
        operations)
            [[ $# -eq 0 ]] || {
                usage
                return 2
            }
            run_proxy cli operations
            ;;
        call)
            [[ $# -gt 0 ]] || {
                usage
                return 2
            }
            run_proxy cli call "$@"
            ;;
        -h | --help) usage ;;
        *)
            usage
            return 2
            ;;
    esac
}

main "$@"
