#!/bin/sh
set -eu

export XDG_CURRENT_DESKTOP=Gellium
export XDG_SESSION_DESKTOP=Gellium
export XDG_SESSION_TYPE=x11

if [ -z "${XDG_RUNTIME_DIR:-}" ] || [ ! -d "${XDG_RUNTIME_DIR}" ]; then
	XDG_RUNTIME_DIR="/tmp/gellium-runtime-$(id -u)"
	mkdir -p "${XDG_RUNTIME_DIR}"
	chmod 0700 "${XDG_RUNTIME_DIR}"
	export XDG_RUNTIME_DIR
fi

if [ -z "${DBUS_SESSION_BUS_ADDRESS:-}" ] && [ "${GELLIUM_DBUS_WRAPPED:-0}" != "1" ] && command -v dbus-run-session >/dev/null 2>&1; then
	exec env GELLIUM_DBUS_WRAPPED=1 dbus-run-session -- "$0" "$@"
fi

SCRIPT_DIR="$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd)"
PROJECT_DIR="$(CDPATH='' cd -- "${SCRIPT_DIR}/.." && pwd)"

if [ -d "${HOME}/.local/bin" ]; then
	export PATH="${HOME}/.local/bin:${PATH}"
fi

if [ -d "${PROJECT_DIR}/build" ]; then
	export PATH="${PROJECT_DIR}/build:${PATH}"
fi

CONFIG_DIR="${XDG_CONFIG_HOME:-${HOME}/.config}/gellium"
mkdir -p "${CONFIG_DIR}"

if [ -x "${CONFIG_DIR}/displays.sh" ]; then
	"${CONFIG_DIR}/displays.sh" || true
elif command -v xrandr >/dev/null 2>&1; then
	xrandr --query | awk '/ connected/{print $1}' | {
		PREV_OUT=""
		while read -r OUT; do
			if [ -z "${PREV_OUT}" ]; then
				xrandr --output "${OUT}" --auto --primary || true
			else
				xrandr --output "${OUT}" --auto --right-of "${PREV_OUT}" || true
			fi
			PREV_OUT="${OUT}"
		done
	}
fi

if [ -x "${CONFIG_DIR}/keyboard.sh" ]; then
	"${CONFIG_DIR}/keyboard.sh" || true
fi

if command -v dbus-update-activation-environment >/dev/null 2>&1; then
	if [ -d /run/systemd/system ]; then
		dbus-update-activation-environment --systemd DISPLAY XAUTHORITY XDG_CURRENT_DESKTOP XDG_SESSION_DESKTOP XDG_SESSION_TYPE 2>/dev/null || true
	else
		dbus-update-activation-environment DISPLAY XAUTHORITY XDG_CURRENT_DESKTOP XDG_SESSION_DESKTOP XDG_SESSION_TYPE 2>/dev/null || true
	fi
fi

WM_PID=""
SHELL_PID=""
WATCHDOG_PID=""
POLKIT_PID=""
AUDIO_PIDS=""

cleanup()
{
	if [ -n "${WATCHDOG_PID}" ]; then
		kill "${WATCHDOG_PID}" 2>/dev/null || true
	fi

	if [ -n "${SHELL_PID}" ]; then
		kill "${SHELL_PID}" 2>/dev/null || true
	fi

	if [ -n "${POLKIT_PID}" ]; then
		kill "${POLKIT_PID}" 2>/dev/null || true
	fi

	for APID in ${AUDIO_PIDS}; do
		kill "${APID}" 2>/dev/null || true
	done

	if [ -n "${WM_PID}" ]; then
		kill "${WM_PID}" 2>/dev/null || true
	fi
}
trap cleanup EXIT

if [ ! -d /run/systemd/system ] && [ "${GELLIUM_NO_AUTO_AUDIO:-0}" != "1" ]; then
	PULSE_RUNNING=0
	if command -v pgrep >/dev/null 2>&1; then
		if pgrep -u "$(id -u)" -x pulseaudio >/dev/null 2>&1; then
			PULSE_RUNNING=1
		fi
	fi
	if [ "${PULSE_RUNNING}" -eq 0 ]; then
		if command -v pipewire >/dev/null 2>&1; then
			PW_RUNNING=0
			if command -v pgrep >/dev/null 2>&1 && pgrep -u "$(id -u)" -x pipewire >/dev/null 2>&1; then
				PW_RUNNING=1
			fi
			if [ "${PW_RUNNING}" -eq 0 ]; then
				pipewire >/dev/null 2>&1 &
				AUDIO_PIDS="${AUDIO_PIDS} $!"
				TRIES=0
				while [ "${TRIES}" -lt 10 ] && [ ! -S "${XDG_RUNTIME_DIR}/pipewire-0" ]; do
					sleep 0.2
					TRIES=$((TRIES + 1))
				done
				sleep 0.3
			fi
			if command -v pipewire-pulse >/dev/null 2>&1; then
				if ! command -v pgrep >/dev/null 2>&1 || ! pgrep -u "$(id -u)" -f "pipewire-pulse" >/dev/null 2>&1; then
					pipewire-pulse >/dev/null 2>&1 &
					AUDIO_PIDS="${AUDIO_PIDS} $!"
				fi
			fi
			WP_RUNNING=0
			if command -v pgrep >/dev/null 2>&1; then
				if pgrep -u "$(id -u)" -x wireplumber >/dev/null 2>&1 || pgrep -u "$(id -u)" -x pipewire-media-session >/dev/null 2>&1; then
					WP_RUNNING=1
				fi
			fi
			if [ "${WP_RUNNING}" -eq 0 ]; then
				if command -v wireplumber >/dev/null 2>&1; then
					wireplumber >/dev/null 2>&1 &
					AUDIO_PIDS="${AUDIO_PIDS} $!"
				elif command -v pipewire-media-session >/dev/null 2>&1; then
					pipewire-media-session >/dev/null 2>&1 &
					AUDIO_PIDS="${AUDIO_PIDS} $!"
				fi
			fi
		elif command -v pulseaudio >/dev/null 2>&1; then
			pulseaudio --start >/dev/null 2>&1 || true
		fi
	fi
fi

if command -v pactl >/dev/null 2>&1; then
	BELL_SAMPLE=""
	for CAND in \
		"${PROJECT_DIR}/data/sounds/bell-window-system.wav" \
		"${XDG_DATA_HOME:-${HOME}/.local/share}/gellium/sounds/bell-window-system.wav" \
		"/usr/local/share/gellium/sounds/bell-window-system.wav" \
		"/usr/share/gellium/sounds/bell-window-system.wav" \
		"/usr/share/sounds/freedesktop/stereo/bell.oga"; do
		if [ -f "${CAND}" ]; then
			BELL_SAMPLE="${CAND}"
			break
		fi
	done
	if [ -n "${BELL_SAMPLE}" ]; then
		(
			TRIES=0
			while [ "${TRIES}" -lt 6 ]; do
				if pactl upload-sample "${BELL_SAMPLE}" bell-window-system >/dev/null 2>&1; then
					break
				fi
				TRIES=$((TRIES + 1))
				sleep 0.5
			done
		) &
	fi
fi

POLKIT_CANDIDATES="
${GELLIUM_POLKIT_AGENT:-}
/usr/libexec/polkit-gnome-authentication-agent-1
/usr/lib/polkit-gnome/polkit-gnome-authentication-agent-1
/usr/lib/policykit-1-gnome/polkit-gnome-authentication-agent-1
/usr/libexec/xfce-polkit
/usr/lib/xfce-polkit/xfce-polkit
/usr/libexec/polkit-mate-authentication-agent-1
/usr/lib/mate-polkit/polkit-mate-authentication-agent-1
/usr/libexec/lxpolkit
/usr/bin/lxpolkit
/usr/libexec/kf6/polkit-kde-authentication-agent-1
/usr/lib/polkit-kde-authentication-agent-1
/usr/bin/lxqt-policykit-agent
"
for AGENT in ${POLKIT_CANDIDATES}; do
	if [ -n "${AGENT}" ] && [ -x "${AGENT}" ]; then
		"${AGENT}" &
		POLKIT_PID=$!
		break
	fi
done

if command -v gellium-watchdog >/dev/null 2>&1; then
	gellium-watchdog &
	WATCHDOG_PID=$!
	if [ -x "${CONFIG_DIR}/autostart.sh" ]; then
		sleep 0.5
		"${CONFIG_DIR}/autostart.sh" &
	fi
	wait "${WATCHDOG_PID}"
else
	gellium-wm &
	WM_PID=$!
	export GELLIUM_WM_PID="${WM_PID}"
	export GELLIUM_SESSION_INIT_DONE=1
	sleep 0.35

	gellium-shell &
	SHELL_PID=$!

	if [ -x "${CONFIG_DIR}/autostart.sh" ]; then
		"${CONFIG_DIR}/autostart.sh" &
	fi

	wait "${WM_PID}"
fi
