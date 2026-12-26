#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"
BUILD_DIR="${PROJECT_DIR}/build"
INSTALL_MODE="user"
PREFIX="/usr/local"
INSTALL_DEPS=0
DEV_MODE=0
UNINSTALL=0
NEEDS_PRIVILEGE=0
PRIVILEGE_CMD=()
PRIVILEGE_PREFIX=""
PRIVILEGE_NOTIFIED=0

source "${SCRIPT_DIR}/installer/common.sh"
source "${SCRIPT_DIR}/installer/dependencies.sh"
source "${SCRIPT_DIR}/installer/operations.sh"

installer_usage()
{
	printf 'Usage: %s [--user | --system] [--prefix PATH] [--uninstall]\n' "${0##*/}"
	printf '  --user         Install to ~/.local/bin (default, no privilege prompt)\n'
	printf '  --system       Install binaries and a display-manager session entry\n'
	printf '  --prefix PATH  Set the system prefix (default: /usr/local)\n'
	printf '  --install-deps Install missing build dependencies using the detected package manager\n'
	printf '  --i-wanna-be-developer  Install devel + test packages for this distro and configure build\n'
	printf '  --uninstall    Remove installed Gellium files; keep dependencies and user configuration\n'
	printf '  --help         Show this help\n'
}

while (($# > 0)); do
	case "$1" in
		--user)
			INSTALL_MODE="user"
			shift
			;;
		--system)
			INSTALL_MODE="system"
			shift
			;;
		--prefix)
			if (($# < 2)); then
				installer_log ERROR '--prefix requires a path'
				exit 2
			fi
			PREFIX="$2"
			shift 2
			;;
		--install-deps)
			INSTALL_DEPS=1
			shift
			;;
		--i-wanna-be-developer)
			DEV_MODE=1
			INSTALL_DEPS=1
			shift
			;;
		--uninstall)
			UNINSTALL=1
			shift
			;;
		--help|-h)
			installer_usage
			exit 0
			;;
		*)
			installer_log ERROR "Unknown option: $1"
			installer_usage >&2
			exit 2
			;;
	esac
done

installer_detect_platform
installer_select_privilege_command
if ((UNINSTALL)); then
	if ((INSTALL_DEPS || DEV_MODE)); then
		installer_log ERROR '--uninstall cannot be combined with --install-deps or --i-wanna-be-developer'
		exit 2
	fi
	if ((DEV_MODE)); then
	installer_source_tag
	installer_log PLATFORM "${DISTRO_NAME} (${OS_NAME})"
	installer_log SOURCE "Tag: ${SOURCE_TAG}"
	installer_log MODE 'developer setup'
	installer_install_dev_dependencies
	installer_check_build_dependencies
	installer_check_dev_dependencies
	NEEDS_PRIVILEGE=0
	local_gen=()
	if command -v ninja >/dev/null 2>&1; then
		local_gen=(-G Ninja)
	fi
	cmake -S "${PROJECT_DIR}" -B "${BUILD_DIR}" "${local_gen[@]}" -DCMAKE_EXPORT_COMPILE_COMMANDS=ON -DBUILD_TESTING=ON
	cmake --build "${BUILD_DIR}"
	installer_log DONE 'Developer environment ready. Run: ctest --test-dir build --output-on-failure --parallel'
	exit 0
fi

installer_validate_system_prefix
	installer_uninstall
	exit 0
fi

if ((DEV_MODE)); then
	installer_source_tag
	installer_log PLATFORM "${DISTRO_NAME} (${OS_NAME})"
	installer_log SOURCE "Tag: ${SOURCE_TAG}"
	installer_log MODE 'developer setup'
	installer_install_dev_dependencies
	installer_check_build_dependencies
	installer_check_dev_dependencies
	NEEDS_PRIVILEGE=0
	local_gen=()
	if command -v ninja >/dev/null 2>&1; then
		local_gen=(-G Ninja)
	fi
	cmake -S "${PROJECT_DIR}" -B "${BUILD_DIR}" "${local_gen[@]}" -DCMAKE_EXPORT_COMPILE_COMMANDS=ON -DBUILD_TESTING=ON
	cmake --build "${BUILD_DIR}"
	installer_log DONE 'Developer environment ready. Run: ctest --test-dir build --output-on-failure --parallel'
	exit 0
fi

installer_validate_system_prefix
installer_source_tag
installer_log PLATFORM "${DISTRO_NAME} (${OS_NAME})"
installer_log SOURCE "Tag: ${SOURCE_TAG}"
installer_log MODE "${INSTALL_MODE} install"
installer_log DEPS 'Checking build tools and library metadata'
if ! installer_check_build_dependencies; then
	if ((INSTALL_DEPS == 0)); then
		exit 1
	fi
	installer_install_build_dependencies
	installer_check_build_dependencies
fi
NEEDS_PRIVILEGE=0
installer_build
installer_install
