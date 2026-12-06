#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"
MOBILE_DISPLAY="${1:-:44}"
MOBILE_SCREEN="${2:-390x844}"

if ! command -v Xephyr >/dev/null 2>&1; then
	printf 'Error: Xephyr is not installed.\n' >&2
	exit 1
fi

Xephyr "${MOBILE_DISPLAY}" -ac -br -noreset -screen "${MOBILE_SCREEN}" &
XEPHYR_PID=$!

cleanup()
{
	kill "${XEPHYR_PID}" 2>/dev/null || true
}
trap cleanup EXIT

for _ in $(seq 1 50); do
	if xrandr --display "${MOBILE_DISPLAY}" >/dev/null 2>&1; then
		break
	fi
	sleep 0.1
done

printf 'Starting Gellium Mobile UI on %s (%s). Close Xephyr or press Ctrl+C to exit.\n' "${MOBILE_DISPLAY}" "${MOBILE_SCREEN}"
DISPLAY="${MOBILE_DISPLAY}" "${PROJECT_DIR}/scripts/start-gellium.sh"
