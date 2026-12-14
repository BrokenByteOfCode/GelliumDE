installer_log()
{
	printf '[%s] %s\n' "$1" "$2"
}

installer_detect_platform()
{
	OS_NAME="$(uname -s)"
	DISTRO_ID="${OS_NAME,,}"
	DISTRO_NAME="${OS_NAME}"
	case "${OS_NAME}" in
		Linux)
			if [[ -r /etc/os-release ]]; then
				. /etc/os-release
				DISTRO_ID="${ID:-linux}"
				DISTRO_ID_LIKE="${ID_LIKE:-}"
				DISTRO_NAME="${PRETTY_NAME:-Linux}"
			fi
			;;
		FreeBSD|OpenBSD|NetBSD|DragonFly)
			DISTRO_ID="${OS_NAME,,}"
			DISTRO_NAME="${OS_NAME} $(uname -r)"
			;;
		*)
			DISTRO_NAME="${OS_NAME} $(uname -r)"
			;;
	esac
}

installer_select_privilege_command()
{
	if ((EUID == 0)) || ((${#PRIVILEGE_CMD[@]} > 0)); then
		return
	fi
	local candidate
	for candidate in sudo doas; do
		if command -v "${candidate}" >/dev/null 2>&1; then
			PRIVILEGE_CMD=("$(command -v "${candidate}")")
			PRIVILEGE_PREFIX="${candidate} "
			return
		fi
	done
	PRIVILEGE_PREFIX='run as administrator: '
}

installer_request_privilege()
{
	if ((EUID == 0)); then
		return
	fi
	installer_select_privilege_command
	if ((${#PRIVILEGE_CMD[@]} == 0)); then
		installer_log ERROR 'This operation needs administrative access, but neither sudo nor doas is available'
		return 1
	fi
	if ((PRIVILEGE_NOTIFIED == 0)); then
		installer_log PRIVILEGE "Using ${PRIVILEGE_CMD[0]}; it will prompt on the first privileged operation"
		PRIVILEGE_NOTIFIED=1
	fi
}

installer_run_privileged()
{
	if ((EUID == 0 || NEEDS_PRIVILEGE == 0)) || ((${#PRIVILEGE_CMD[@]} == 0)); then
		"$@"
	else
		"${PRIVILEGE_CMD[@]}" "$@"
	fi
}

installer_needs_privilege()
{
	local path="$1"
	while [[ ! -e "${path}" ]]; do
		path="$(dirname "${path}")"
	done
	[[ ! -w "${path}" ]]
}

installer_set_paths()
{
	if [[ "${INSTALL_MODE}" == "user" ]]; then
		BIN_DIR="${HOME}/.local/bin"
		SESSION_DIR=""
	else
		BIN_DIR="${PREFIX%/}/bin"
		if [[ "${OS_NAME}" == "Linux" && "${PREFIX%/}" == "/usr/local" ]]; then
			SESSION_DIR="/usr/share/xsessions"
		else
			SESSION_DIR="${PREFIX%/}/share/xsessions"
		fi
	fi
}

installer_validate_system_prefix()
{
	if [[ "${INSTALL_MODE}" != "system" ]]; then
		return
	fi
	if [[ "${PREFIX}" != /* || "${PREFIX}" == "/" ]]; then
		installer_log ERROR 'System prefix must be an absolute path other than /'
		return 1
	fi
	if [[ ! "${PREFIX}" =~ ^/[A-Za-z0-9._/-]+$ || "/${PREFIX}/" == *"/../"* ]]; then
		installer_log ERROR 'System prefix may contain only path-safe ASCII characters and no parent traversal'
		return 1
	fi
}

installer_source_tag()
{
	if command -v git >/dev/null 2>&1 && git -C "${PROJECT_DIR}" rev-parse --is-inside-work-tree >/dev/null 2>&1; then
		SOURCE_TAG="$(git -C "${PROJECT_DIR}" describe --tags --always --dirty)"
	else
		SOURCE_TAG="source"
	fi
}
