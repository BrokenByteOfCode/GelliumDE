#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"
TEST_DISPLAY="${1:-:42}"

Xephyr "${TEST_DISPLAY}" -ac -br -noreset -screen 1600x760 &
XEPHYR_PID=$!

cleanup()
{
	kill "${XEPHYR_PID}" 2>/dev/null || true
}
trap cleanup EXIT

sleep 0.9
xrandr --display "${TEST_DISPLAY}" --setmonitor MonLeft 1000/260x700/180+0+60 default
xrandr --display "${TEST_DISPLAY}" --setmonitor MonRight 600/160x580/150+1000+0 none

DISPLAY="${TEST_DISPLAY}" "${PROJECT_DIR}/scripts/start-gellium.sh"
