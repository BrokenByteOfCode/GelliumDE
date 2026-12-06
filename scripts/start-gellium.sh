#!/usr/bin/env bash
set -euo pipefail

export XDG_CURRENT_DESKTOP=Gellium
export XDG_SESSION_DESKTOP=Gellium
export XDG_SESSION_TYPE=x11

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"

if [ -d "${HOME}/.local/bin" ]; then
	export PATH="${HOME}/.local/bin:${PATH}"
fi

if [ -d "${PROJECT_DIR}/build" ]; then
	export PATH="${PROJECT_DIR}/build:${PATH}"
fi

CONFIG_DIR="${HOME}/.config/gellium"
mkdir -p "${CONFIG_DIR}"

if [ -x "${CONFIG_DIR}/displays.sh" ]; then
	"${CONFIG_DIR}/displays.sh" || true
elif command -v xrandr >/dev/null 2>&1; then
	PREV_OUT=""
	while read -r OUT _; do
		if [ -z "${PREV_OUT}" ]; then
			xrandr --output "${OUT}" --auto --primary || true
		else
			xrandr --output "${OUT}" --auto --right-of "${PREV_OUT}" || true
		fi

		PREV_OUT="${OUT}"
	done < <(xrandr --query | awk '/ connected/{print $1}')
fi

if [ -x "${CONFIG_DIR}/keyboard.sh" ]; then
	"${CONFIG_DIR}/keyboard.sh" || true
fi

if command -v dbus-update-activation-environment >/dev/null 2>&1; then
	dbus-update-activation-environment --systemd DISPLAY XAUTHORITY XDG_CURRENT_DESKTOP 2>/dev/null || true
fi

WM_PID=""
SHELL_PID=""
POLKIT_PID=""

cleanup()
{
	if [ -n "${SHELL_PID}" ]; then
		kill "${SHELL_PID}" 2>/dev/null || true
	fi

	if [ -n "${POLKIT_PID}" ]; then
		kill "${POLKIT_PID}" 2>/dev/null || true
	fi

	if [ -n "${WM_PID}" ]; then
		kill "${WM_PID}" 2>/dev/null || true
	fi
}
trap cleanup EXIT

if [ -x "/usr/lib/polkit-gnome/polkit-gnome-authentication-agent-1" ]; then
	/usr/lib/polkit-gnome/polkit-gnome-authentication-agent-1 &
	POLKIT_PID=$!
fi

gellium-wm &
WM_PID=$!
export GELLIUM_WM_PID="${WM_PID}"
sleep 0.35

gellium-shell &
SHELL_PID=$!

if [ -x "${CONFIG_DIR}/autostart.sh" ]; then
	"${CONFIG_DIR}/autostart.sh" &
fi

wait "${WM_PID}"
