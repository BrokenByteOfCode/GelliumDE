installer_resolve_distro_family()
{
	local token
	for token in "${DISTRO_ID}" ${DISTRO_ID_LIKE:-}; do
		case "${token}" in
			void)
				printf 'void\n'
				return
				;;
			debian|ubuntu|linuxmint|pop)
				printf 'debian\n'
				return
				;;
			fedora|rhel|centos|rocky|almalinux)
				printf 'fedora\n'
				return
				;;
			arch|manjaro|endeavouros)
				printf 'arch\n'
				return
				;;
			opensuse*|suse)
				printf 'suse\n'
				return
				;;
			alpine)
				printf 'alpine\n'
				return
				;;
			freebsd|openbsd|netbsd)
				printf '%s\n' "${token}"
				return
				;;
		esac
	done
	printf '%s\n' "${DISTRO_ID}"
}

installer_dependency_hint()
{
	local family
	family="$(installer_resolve_distro_family)"
	case "${family}" in
		void)
			installer_log DEPS "Void Linux package hint: ${PRIVILEGE_PREFIX}xbps-install -S base-devel cmake ninja pkg-config shaderc libX11-devel libXext-devel libXrandr-devel libXrender-devel libXfixes-devel libXcomposite-devel libXdamage-devel libxcb-devel Vulkan-Headers vulkan-loader-devel MesaLib-devel freetype-devel fontconfig-devel libpng-devel libjpeg-turbo-devel dbus-devel"
			;;
		debian)
			installer_log DEPS "Debian/Ubuntu package hint: ${PRIVILEGE_PREFIX}apt install build-essential cmake ninja-build pkg-config glslc libx11-dev libxext-dev libxrandr-dev libxrender-dev libxfixes-dev libxcomposite-dev libxdamage-dev libx11-xcb-dev libxcb1-dev libxcb-dri3-dev libvulkan-dev libgl-dev libfreetype-dev libfontconfig1-dev libpng-dev libjpeg-dev libdbus-1-dev"
			;;
		fedora)
			installer_log DEPS "Fedora/RHEL package hint: ${PRIVILEGE_PREFIX}dnf install gcc cmake ninja-build pkgconf-pkg-config shaderc libX11-devel libXext-devel libXrandr-devel libXrender-devel libXfixes-devel libXcomposite-devel libXdamage-devel libx11-xcb-devel libxcb-devel vulkan-headers vulkan-loader-devel mesa-libGL-devel freetype-devel fontconfig-devel libpng-devel libjpeg-turbo-devel dbus-devel"
			;;
		arch)
			installer_log DEPS "Arch package hint: ${PRIVILEGE_PREFIX}pacman -S --needed base-devel cmake ninja pkgconf shaderc libx11 libxext libxrandr libxrender libxfixes libxcomposite libxdamage libxcb vulkan-headers vulkan-icd-loader libglvnd freetype2 fontconfig libpng libjpeg-turbo dbus"
			;;
		suse)
			installer_log DEPS "openSUSE package hint: ${PRIVILEGE_PREFIX}zypper install gcc cmake ninja pkg-config shaderc libX11-devel libXext-devel libXrandr-devel libXrender-devel libXfixes-devel libXcomposite-devel libXdamage-devel libxcb-devel vulkan-headers Mesa-libGL-devel freetype2-devel fontconfig-devel libpng16-devel libjpeg8-devel dbus-1-devel"
			;;
		alpine)
			installer_log DEPS "Alpine package hint: ${PRIVILEGE_PREFIX}apk add build-base cmake ninja pkgconf shaderc shaderc-dev libx11-dev libxext-dev libxrandr-dev libxrender-dev libxfixes-dev libxcomposite-dev libxdamage-dev libxcb-dev vulkan-headers vulkan-loader-dev mesa-dev freetype-dev fontconfig-dev libpng-dev libjpeg-turbo-dev dbus-dev"
			;;
		freebsd)
			installer_log DEPS "FreeBSD package hint: ${PRIVILEGE_PREFIX}pkg install cmake ninja pkgconf shaderc libX11 libXext libXrandr libXrender libXfixes libXcomposite libXdamage libxcb vulkan-headers mesa-libs freetype2 fontconfig png jpeg-turbo dbus"
			;;
		openbsd)
			installer_log DEPS 'OpenBSD: install CMake, Ninja, pkgconf, shaderc/glslc, X11/XCB, Vulkan, Mesa, FreeType, Fontconfig, PNG, JPEG, and D-Bus development packages with pkg_add or ports; confirm Vulkan/XCB DRI3 support is available.'
			;;
		netbsd)
			installer_log DEPS 'NetBSD: install CMake, Ninja, pkgconf, shaderc/glslc, X11/XCB, Vulkan, Mesa, FreeType, Fontconfig, PNG, JPEG, and D-Bus development packages with pkgin or pkgsrc; confirm Vulkan/XCB DRI3 support is available.'
			;;
		*)
			installer_log DEPS 'Install CMake, Ninja (optional), pkg-config, glslc, X11/XCB, Vulkan, OpenGL, FreeType, Fontconfig, PNG, JPEG, and D-Bus development packages for this platform.'
			;;
	esac
}

installer_check_build_dependencies()
{
	local missing=()
	local tool
	for tool in cmake pkg-config; do
		if ! command -v "${tool}" >/dev/null 2>&1; then
			missing+=("${tool}")
		fi
	done
	if ! command -v glslc >/dev/null 2>&1; then
		missing+=(glslc)
	fi
	if ! command -v cc >/dev/null 2>&1 && ! command -v gcc >/dev/null 2>&1 && ! command -v clang >/dev/null 2>&1; then
		missing+=(cc)
	fi
	if ((${#missing[@]} > 0)); then
		installer_log ERROR "Missing build tools: ${missing[*]}"
		installer_dependency_hint
		return 1
	fi

	local missing_modules=()
	local module
	local required_modules=(x11 xext xrandr xrender xfixes xcomposite xdamage x11-xcb xcb xcb-dri3 vulkan gl freetype2 fontconfig libpng libjpeg dbus-1)
	for module in "${required_modules[@]}"; do
		if ! pkg-config --exists "${module}"; then
			missing_modules+=("${module}")
		fi
	done
	if ((${#missing_modules[@]} > 0)); then
		installer_log ERROR "Missing development modules: ${missing_modules[*]}"
		installer_dependency_hint
		return 1
	fi
}

installer_install_build_dependencies()
{
	local packages=()
	local manager=""
	local family
	family="$(installer_resolve_distro_family)"
	case "${family}" in
		void)
			manager="xbps-install"
			packages=(base-devel cmake ninja pkg-config shaderc libX11-devel libXext-devel libXrandr-devel libXrender-devel libXfixes-devel libXcomposite-devel libXdamage-devel libxcb-devel Vulkan-Headers vulkan-loader-devel MesaLib-devel freetype-devel fontconfig-devel libpng-devel libjpeg-turbo-devel dbus-devel)
			;;
		debian)
			manager="apt-get"
			packages=(build-essential cmake ninja-build pkg-config glslc libx11-dev libxext-dev libxrandr-dev libxrender-dev libxfixes-dev libxcomposite-dev libxdamage-dev libx11-xcb-dev libxcb1-dev libxcb-dri3-dev libvulkan-dev libgl-dev libfreetype-dev libfontconfig1-dev libpng-dev libjpeg-dev libdbus-1-dev)
			;;
		fedora)
			manager="dnf"
			packages=(gcc cmake ninja-build pkgconf-pkg-config shaderc libX11-devel libXext-devel libXrandr-devel libXrender-devel libXfixes-devel libXcomposite-devel libXdamage-devel libx11-xcb-devel libxcb-devel vulkan-headers vulkan-loader-devel mesa-libGL-devel freetype-devel fontconfig-devel libpng-devel libjpeg-turbo-devel dbus-devel)
			;;
		arch)
			manager="pacman"
			packages=(base-devel cmake ninja pkgconf shaderc libx11 libxext libxrandr libxrender libxfixes libxcomposite libxdamage libxcb vulkan-headers vulkan-icd-loader libglvnd freetype2 fontconfig libpng libjpeg-turbo dbus)
			;;
		suse)
			manager="zypper"
			packages=(gcc cmake ninja pkg-config shaderc libX11-devel libXext-devel libXrandr-devel libXrender-devel libXfixes-devel libXcomposite-devel libXdamage-devel libxcb-devel vulkan-headers Mesa-libGL-devel freetype2-devel fontconfig-devel libpng16-devel libjpeg8-devel dbus-1-devel)
			;;
		alpine)
			manager="apk"
			packages=(build-base cmake ninja pkgconf shaderc shaderc-dev libx11-dev libxext-dev libxrandr-dev libxrender-dev libxfixes-dev libxcomposite-dev libxdamage-dev libxcb-dev vulkan-headers vulkan-loader-dev mesa-dev freetype-dev fontconfig-dev libpng-dev libjpeg-turbo-dev dbus-dev)
			;;
		freebsd)
			manager="pkg"
			packages=(cmake ninja pkgconf shaderc libX11 libXext libXrandr libXrender libXfixes libXcomposite libXdamage libxcb vulkan-headers mesa-libs freetype2 fontconfig png jpeg-turbo dbus)
			;;
		*)
			installer_log ERROR 'Automatic dependency installation is not configured for this OS; use the package hints above'
			return 1
			;;
	esac

	if ! command -v "${manager}" >/dev/null 2>&1; then
		installer_log ERROR "Required package manager not found: ${manager}"
		return 1
	fi
	NEEDS_PRIVILEGE=1
	installer_request_privilege
	installer_log DEPS "Installing build dependencies with ${manager}"
	case "${manager}" in
		xbps-install)
			installer_run_privileged xbps-install -Sy "${packages[@]}"
			;;
		apt-get)
			installer_run_privileged apt-get update
			installer_run_privileged apt-get install -y "${packages[@]}"
			;;
		dnf)
			installer_run_privileged dnf install -y "${packages[@]}"
			;;
		pacman)
			installer_run_privileged pacman -S --needed --noconfirm "${packages[@]}"
			;;
		zypper)
			installer_run_privileged zypper --non-interactive install "${packages[@]}"
			;;
		apk)
			installer_run_privileged apk add --no-cache "${packages[@]}"
			;;
		pkg)
			installer_run_privileged pkg install -y "${packages[@]}"
			;;
	esac
	NEEDS_PRIVILEGE=0
}

installer_dev_dependency_hint()
{
	local family
	family="$(installer_resolve_distro_family)"
	case "${family}" in
		void)
			installer_log DEPS "Void Linux developer hint: ${PRIVILEGE_PREFIX}xbps-install -S git gdb xorg-server-xephyr xorg-server-xvfb xrandr libXtst python3 python3-Pillow dbus glib"
			;;
		debian)
			installer_log DEPS "Debian/Ubuntu developer hint: ${PRIVILEGE_PREFIX}apt install git gdb xserver-xephyr xvfb x11-xserver-utils libxtst6 python3 python3-pil dbus libglib2.0-bin"
			;;
		fedora)
			installer_log DEPS "Fedora/RHEL developer hint: ${PRIVILEGE_PREFIX}dnf install git gdb xorg-x11-server-Xephyr xorg-x11-server-Xvfb xrandr libXtst python3 python3-pillow dbus-daemon glib2"
			;;
		arch)
			installer_log DEPS "Arch developer hint: ${PRIVILEGE_PREFIX}pacman -S --needed git gdb xorg-server-xephyr xorg-server-xvfb xorg-xrandr libxtst python python-pillow dbus glib2"
			;;
		suse)
			installer_log DEPS "openSUSE developer hint: ${PRIVILEGE_PREFIX}zypper install git gdb xorg-x11-server-extra xorg-x11-server-Xvfb xrandr libXtst6 python3 python3-Pillow dbus-1 glib2-tools"
			;;
		alpine)
			installer_log DEPS "Alpine developer hint: ${PRIVILEGE_PREFIX}apk add git gdb xorg-server-xephyr xvfb xrandr libxtst python3 py3-pillow dbus glib-dev"
			;;
		freebsd)
			installer_log DEPS "FreeBSD developer hint: ${PRIVILEGE_PREFIX}pkg install git gdb xephyr xorg-vfbserver xrandr libXtst python3 py311-pillow dbus glib"
			;;
		*)
			installer_log DEPS 'Install git, gdb, Xephyr, Xvfb, xrandr, libXtst, Python 3 + Pillow, dbus-run-session, and gdbus for full developer and test support.'
			;;
	esac
}

installer_check_dev_dependencies()
{
	local missing=()
	local tool
	for tool in Xephyr Xvfb xrandr python3 dbus-run-session gdbus git gdb; do
		if ! command -v "${tool}" >/dev/null 2>&1; then
			missing+=("${tool}")
		fi
	done
	if ((${#missing[@]} > 0)); then
		installer_log WARN "Missing optional developer/test tools: ${missing[*]}"
		installer_dev_dependency_hint
	fi
}

installer_install_dev_dependencies()
{
	installer_install_build_dependencies

	local packages=()
	local manager=""
	local family
	family="$(installer_resolve_distro_family)"
	case "${family}" in
		void)
			manager="xbps-install"
			packages=(git gdb xorg-server-xephyr xorg-server-xvfb xrandr libXtst python3 python3-Pillow dbus glib)
			;;
		debian)
			manager="apt-get"
			packages=(git gdb xserver-xephyr xvfb x11-xserver-utils libxtst6 python3 python3-pil dbus libglib2.0-bin)
			;;
		fedora)
			manager="dnf"
			packages=(git gdb xorg-x11-server-Xephyr xorg-x11-server-Xvfb xrandr libXtst python3 python3-pillow dbus-daemon glib2)
			;;
		arch)
			manager="pacman"
			packages=(git gdb xorg-server-xephyr xorg-server-xvfb xorg-xrandr libxtst python python-pillow dbus glib2)
			;;
		suse)
			manager="zypper"
			packages=(git gdb xorg-x11-server-extra xorg-x11-server-Xvfb xrandr libXtst6 python3 python3-Pillow dbus-1 glib2-tools)
			;;
		alpine)
			manager="apk"
			packages=(git gdb xorg-server-xephyr xvfb xrandr libxtst python3 py3-pillow dbus glib-dev)
			;;
		freebsd)
			manager="pkg"
			packages=(git gdb xephyr xorg-vfbserver xrandr libXtst python3 py311-pillow dbus glib)
			;;
		*)
			installer_log WARN 'Automatic developer package installation is not configured for this OS; use the hints above'
			return 0
			;;
	esac

	if ! command -v "${manager}" >/dev/null 2>&1; then
		installer_log ERROR "Required package manager not found: ${manager}"
		return 1
	fi
	NEEDS_PRIVILEGE=1
	installer_request_privilege
	installer_log DEPS "Installing developer and test dependencies with ${manager}"
	case "${manager}" in
		xbps-install)
			installer_run_privileged xbps-install -Sy "${packages[@]}"
			;;
		apt-get)
			installer_run_privileged apt-get install -y "${packages[@]}"
			;;
		dnf)
			installer_run_privileged dnf install -y "${packages[@]}"
			;;
		pacman)
			installer_run_privileged pacman -S --needed --noconfirm "${packages[@]}"
			;;
		zypper)
			installer_run_privileged zypper --non-interactive install "${packages[@]}"
			;;
		apk)
			installer_run_privileged apk add --no-cache "${packages[@]}"
			;;
		pkg)
			installer_run_privileged pkg install -y "${packages[@]}"
			;;
	esac
	NEEDS_PRIVILEGE=0
}
