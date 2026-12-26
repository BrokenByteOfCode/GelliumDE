installer_build()
{
	local generator_args=()
	if [[ -f "${BUILD_DIR}/CMakeCache.txt" ]]; then
		installer_log BUILD 'Reusing the configured build directory'
	elif command -v ninja >/dev/null 2>&1; then
		generator_args=(-G Ninja)
		installer_log BUILD 'Using Ninja generator'
	else
		installer_log BUILD 'Ninja not found; using CMake default generator'
	fi

	installer_log CONFIGURE 'Configuring GelliumDE'
	cmake -S "${PROJECT_DIR}" -B "${BUILD_DIR}" -DCMAKE_INSTALL_PREFIX="${PREFIX}" -DBUILD_TESTING=OFF "${generator_args[@]}"
	installer_log BUILD 'Compiling binaries'
	cmake --build "${BUILD_DIR}"
}

installer_set_portal_paths()
{
	if [[ "${INSTALL_MODE}" == "user" ]]; then
		local data_home="${XDG_DATA_HOME:-${HOME}/.local/share}"
		local config_home="${XDG_CONFIG_HOME:-${HOME}/.config}"
		PORTAL_SHARE_DIR="${data_home}/xdg-desktop-portal"
		PORTAL_CONFIG_DIR="${config_home}/xdg-desktop-portal"
		DBUS_SERVICE_DIR="${data_home}/dbus-1/services"
	else
		local data_prefix="${PREFIX%/}"
		if [[ "${data_prefix}" == "/usr/local" ]]; then
			data_prefix="/usr/share"
		else
			data_prefix="${data_prefix}/share"
		fi
		PORTAL_SHARE_DIR="${data_prefix}/xdg-desktop-portal"
		PORTAL_CONFIG_DIR="${data_prefix}/xdg-desktop-portal"
		DBUS_SERVICE_DIR="${data_prefix}/dbus-1/services"
	fi
}

installer_portal_service_file()
{
	local destination="$1"
	local executable="${BIN_DIR}/gellium-portal"
	local escaped_executable
	escaped_executable="$(printf '%s' "${executable}" | sed 's/[\\"]/\\&/g')"
	{
		printf '[D-BUS Service]\n'
		printf 'Name=org.freedesktop.impl.portal.desktop.gellium\n'
		printf 'Exec="%s"\n' "${escaped_executable}"
	} > "${destination}"
}

installer_install_portal_files()
{
	installer_set_portal_paths
	installer_install_file "${BUILD_DIR}/gellium-portal" "${BIN_DIR}/gellium-portal" 0755
	local portal_descriptor_dir="${PORTAL_SHARE_DIR}/portals"
	local service_file="${BUILD_DIR}/org.freedesktop.impl.portal.desktop.gellium.service"
	installer_portal_service_file "${service_file}"
	local directories=("${portal_descriptor_dir}" "${PORTAL_CONFIG_DIR}" "${DBUS_SERVICE_DIR}")
	local directory
	for directory in "${directories[@]}"; do
		if [[ "${INSTALL_MODE}" == "system" ]] && ((EUID != 0)) && installer_needs_privilege "${directory}"; then
			NEEDS_PRIVILEGE=1
			installer_request_privilege
			installer_run_privileged install -d -m 0755 "${directory}"
		else
			install -d -m 0755 "${directory}"
		fi
	done
	installer_install_file "${PROJECT_DIR}/data/portal/gellium.portal" "${portal_descriptor_dir}/gellium.portal" 0644
	installer_install_file "${PROJECT_DIR}/data/portal/gellium-portals.conf" "${PORTAL_CONFIG_DIR}/gellium-portals.conf" 0644
	installer_install_file "${service_file}" "${DBUS_SERVICE_DIR}/org.freedesktop.impl.portal.desktop.gellium.service" 0644
}

installer_prepare_target_privileges()
{
	NEEDS_PRIVILEGE=0
	if [[ "${INSTALL_MODE}" != "system" ]]; then
		return
	fi
	if ((EUID != 0)) && installer_needs_privilege "${BIN_DIR}"; then
		NEEDS_PRIVILEGE=1
		installer_request_privilege
	elif ((EUID != 0)); then
		installer_log PRIVILEGE 'Binary destination is writable; installing binaries as the current user'
	fi
}

installer_install_file()
{
	local source_path="$1"
	local destination_path="$2"
	local mode="$3"
	NEEDS_PRIVILEGE=0
	if [[ "${INSTALL_MODE}" == "system" ]] && ((EUID != 0)) &&
		installer_needs_privilege "$(dirname "${destination_path}")"; then
		NEEDS_PRIVILEGE=1
		installer_request_privilege
		installer_run_privileged install -m "${mode}" "${source_path}" "${destination_path}"
	else
		install -m "${mode}" "${source_path}" "${destination_path}"
	fi
}

installer_install()
{
	installer_set_paths
	installer_prepare_target_privileges
	installer_log INSTALL "Installing binaries to ${BIN_DIR}"
	if ((NEEDS_PRIVILEGE)); then
		installer_run_privileged install -d -m 0755 "${BIN_DIR}" "${BIN_DIR%/bin}/lib"
	else
		install -d -m 0755 "${BIN_DIR}" "${BIN_DIR%/bin}/lib"
	fi
	installer_install_file "${BUILD_DIR}/gellium-wm" "${BIN_DIR}/gellium-wm" 0755
	installer_install_file "${BUILD_DIR}/gellium-shell" "${BIN_DIR}/gellium-shell" 0755
	installer_install_file "${BUILD_DIR}/gellium-settings" "${BIN_DIR}/gellium-settings" 0755
	installer_install_file "${BUILD_DIR}/gellium-canopener" "${BIN_DIR}/gellium-canopener" 0755
	installer_install_file "${BUILD_DIR}/gellium-file-manager" "${BIN_DIR}/gellium-file-manager" 0755
	installer_install_file "${BUILD_DIR}/gellium-locator" "${BIN_DIR}/gellium-locator" 0755
	installer_install_file "${BUILD_DIR}/gellium-sudoficy" "${BIN_DIR}/gellium-sudoficy" 0755
	if [[ -f "${BUILD_DIR}/gellium-urenium" ]]; then
		installer_install_file "${BUILD_DIR}/gellium-urenium" "${BIN_DIR}/gellium-urenium" 0755
	fi
	installer_install_file "${BUILD_DIR}/src/corban/libcorban.so.0.1.1" "${BIN_DIR%/bin}/lib/libcorban.so.0" 0755
	installer_install_file "${BUILD_DIR}/src/corban/libcorban_x11.so.0.1.1" "${BIN_DIR%/bin}/lib/libcorban_x11.so.0" 0755
	installer_install_file "${BUILD_DIR}/gellium-ctl" "${BIN_DIR}/gellium-ctl" 0755
	installer_install_file "${BUILD_DIR}/gellium-watchdog" "${BIN_DIR}/gellium-watchdog" 0755
	installer_install_file "${PROJECT_DIR}/scripts/start-gellium.sh" "${BIN_DIR}/start-gellium.sh" 0755
	local language_data_dir="${BIN_DIR%/bin}/share"
	if [[ "${INSTALL_MODE}" == "user" ]]; then
		language_data_dir="${XDG_DATA_HOME:-${HOME}/.local/share}"
	fi
	local language_dir="${language_data_dir}/gellium/language"
	if [[ "${INSTALL_MODE}" == "system" ]] && ((EUID != 0)) && installer_needs_privilege "${language_dir}"; then
		NEEDS_PRIVILEGE=1
		installer_request_privilege
		installer_run_privileged install -d -m 0755 "${language_dir}"
	else
		install -d -m 0755 "${language_dir}"
	fi
	local language_file
	for language_file in "${PROJECT_DIR}"/data/language/*.toml; do
		installer_install_file "${language_file}" "${language_dir}/${language_file##*/}" 0644
	done
	local icons_dir="${language_data_dir}/gellium/icons"
	local systems_icons_dir="${icons_dir}/systems"
	if [[ "${INSTALL_MODE}" == "system" ]] && ((EUID != 0)) && installer_needs_privilege "${icons_dir}"; then
		NEEDS_PRIVILEGE=1
		installer_request_privilege
		installer_run_privileged install -d -m 0755 "${icons_dir}" "${systems_icons_dir}"
	else
		install -d -m 0755 "${icons_dir}" "${systems_icons_dir}"
	fi
	installer_install_file "${PROJECT_DIR}/data/icons/flags.png" "${icons_dir}/flags.png" 0644
	local app_icon_dir="${language_data_dir}/icons/hicolor/128x128/apps"
	if [[ "${INSTALL_MODE}" == "system" ]] && ((EUID != 0)) && installer_needs_privilege "${app_icon_dir}"; then
		NEEDS_PRIVILEGE=1
		installer_request_privilege
		installer_run_privileged install -d -m 0755 "${app_icon_dir}"
	else
		install -d -m 0755 "${app_icon_dir}"
	fi
	installer_install_file "${PROJECT_DIR}/data/icons/gellium-file-manager.png" "${app_icon_dir}/gellium-file-manager.png" 0644
	local system_icon_file
	for system_icon_file in "${PROJECT_DIR}"/data/icons/systems/*.png; do
		installer_install_file "${system_icon_file}" "${systems_icons_dir}/${system_icon_file##*/}" 0644
	done
	local sounds_dir="${language_data_dir}/gellium/sounds"
	if [[ "${INSTALL_MODE}" == "system" ]] && ((EUID != 0)) && installer_needs_privilege "${sounds_dir}"; then
		NEEDS_PRIVILEGE=1
		installer_request_privilege
		installer_run_privileged install -d -m 0755 "${sounds_dir}"
	else
		install -d -m 0755 "${sounds_dir}"
	fi
	installer_install_file "${PROJECT_DIR}/data/sounds/bell-window-system.wav" "${sounds_dir}/bell-window-system.wav" 0644
	installer_install_portal_files

	local apps_dir="${language_data_dir}/applications"
	if [[ "${INSTALL_MODE}" == "system" ]] && ((EUID != 0)) && installer_needs_privilege "${apps_dir}"; then
		NEEDS_PRIVILEGE=1
		installer_request_privilege
		installer_run_privileged install -d -m 0755 "${apps_dir}"
	else
		install -d -m 0755 "${apps_dir}"
	fi
	local desktop_file
	for desktop_file in "${PROJECT_DIR}"/data/applications/*.desktop; do
		if [[ -f "${desktop_file}" ]]; then
			installer_install_file "${desktop_file}" "${apps_dir}/${desktop_file##*/}" 0644
		fi
	done

	if [[ -n "${SESSION_DIR}" ]]; then
		local session_file="${BUILD_DIR}/gellium.desktop"
		local session_bin_dir="${BIN_DIR//&/\\&}"
		session_bin_dir="${session_bin_dir//|/\\|}"
		sed "s|/usr/local/bin|${session_bin_dir}|g" "${PROJECT_DIR}/data/xsessions/gellium.desktop" > "${session_file}"
		installer_log INSTALL "Installing display-manager session to ${SESSION_DIR}"
		if [[ "${INSTALL_MODE}" == "system" ]] && ((EUID != 0)) &&
			installer_needs_privilege "${SESSION_DIR}"; then
			NEEDS_PRIVILEGE=1
			installer_request_privilege
			installer_run_privileged install -d -m 0755 "${SESSION_DIR}"
		else
			install -d -m 0755 "${SESSION_DIR}"
		fi
		installer_install_file "${session_file}" "${SESSION_DIR}/gellium.desktop" 0644
	fi
	mkdir -p "${XDG_CONFIG_HOME:-${HOME}/.config}/gellium"
	installer_log DONE "Installed GelliumDE (${SOURCE_TAG})"
	if [[ "${INSTALL_MODE}" == "user" ]]; then
		installer_log PATH "Add ${BIN_DIR} to PATH if it is not already present"
		installer_log SESSION 'Use --system to install a display-manager session entry'
	else
		installer_log SESSION "Display-manager session installed in ${SESSION_DIR}"
	fi
}

installer_uninstall()
{
	installer_set_paths
	installer_set_portal_paths
	local language_data_dir="${BIN_DIR%/bin}/share"
	if [[ "${INSTALL_MODE}" == "user" ]]; then
		language_data_dir="${XDG_DATA_HOME:-${HOME}/.local/share}"
	fi
	local has_installed_files=0
	local portal_descriptor_dir="${PORTAL_SHARE_DIR}/portals"
	local uninstall_files=(
		"${BIN_DIR}/gellium-wm"
		"${BIN_DIR}/gellium-shell"
		"${BIN_DIR}/gellium-settings"
		"${BIN_DIR}/gellium-canopener"
		"${BIN_DIR}/gellium-file-manager"
		"${BIN_DIR}/gellium-locator"
		"${BIN_DIR}/gellium-sudoficy"
		"${BIN_DIR}/gellium-urenium"
		"${BIN_DIR%/bin}/lib/libcorban.so.0"
		"${BIN_DIR%/bin}/lib/libcorban_x11.so.0"
		"${BIN_DIR}/gellium-ctl"
		"${BIN_DIR}/gellium-watchdog"
		"${BIN_DIR}/gellium-portal"
		"${BIN_DIR}/start-gellium.sh"
		"${language_data_dir}/gellium/language/english.toml"
		"${language_data_dir}/gellium/language/ukrainian.toml"
		"${language_data_dir}/gellium/language/belarusian.toml"
		"${language_data_dir}/gellium/icons/flags.png"
		"${language_data_dir}/gellium/icons/systems"
		"${language_data_dir}/gellium/sounds/bell-window-system.wav"
		"${language_data_dir}/icons/hicolor/128x128/apps/gellium-file-manager.png"
		"${language_data_dir}/applications/gellium-file-manager.desktop"
		"${portal_descriptor_dir}/gellium.portal"
		"${PORTAL_CONFIG_DIR}/gellium-portals.conf"
		"${DBUS_SERVICE_DIR}/org.freedesktop.impl.portal.desktop.gellium.service"
	)
	if [[ -n "${SESSION_DIR}" ]]; then
		uninstall_files+=("${SESSION_DIR}/gellium.desktop")
	fi

	local file_path
	for file_path in "${uninstall_files[@]}"; do
		if [[ -e "${file_path}" ]]; then
			has_installed_files=1
		fi
	done

	installer_log UNINSTALL "Removing Gellium binaries from ${BIN_DIR}"
	if [[ -n "${SESSION_DIR}" && -e "${SESSION_DIR}/gellium.desktop" ]]; then
		installer_log UNINSTALL "Removing session entry from ${SESSION_DIR}"
	fi
	for file_path in "${uninstall_files[@]}"; do
		if [[ -e "${file_path}" ]]; then
			NEEDS_PRIVILEGE=0
			if [[ "${INSTALL_MODE}" == "system" ]] && ((EUID != 0)) &&
				installer_needs_privilege "$(dirname "${file_path}")"; then
				NEEDS_PRIVILEGE=1
				installer_request_privilege
			fi
			if [[ -d "${file_path}" ]]; then
				installer_run_privileged rm -rf "${file_path}"
			else
				installer_run_privileged rm -f "${file_path}"
			fi
		fi
	done
	if ((has_installed_files == 0)); then
		installer_log DONE 'No installed Gellium files were found; dependencies and user configuration were left untouched'
	else
		installer_log DONE 'Removed Gellium files; dependencies and user configuration were kept'
	fi
}
