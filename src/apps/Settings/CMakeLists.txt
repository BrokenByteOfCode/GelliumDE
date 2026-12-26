include("${CMAKE_SOURCE_DIR}/cmake/GenerateAbout.cmake")
set(VEIL_ABOUT_INFO_HEADER "${CMAKE_CURRENT_BINARY_DIR}/veilAboutInfo.h")
gellium_generate_about(
	"${VEIL_ABOUT_INFO_HEADER}"
	"${CMAKE_SOURCE_DIR}/LICENSES/manifest.txt"
	"${CMAKE_SOURCE_DIR}"
	"${PROJECT_VERSION}"
	"${GELLIUM_BUILD_TYPE}"
	"${GELLIUM_COMPILER}"
	"${GELLIUM_GIT_COMMIT}"
)

add_library(gellium_settings_network_backend STATIC
	tabs/network/veilSettingsNetworkBackend.c
	tabs/network/veilSettingsNetworkAltBackends.c
)
target_compile_definitions(gellium_settings_network_backend PRIVATE
	GELLIUM_SUDOFICY_BIN="${CMAKE_INSTALL_FULL_BINDIR}/gellium-sudoficy"
	GELLIUM_SUDOFICY_BUILD_BIN="${CMAKE_BINARY_DIR}/gellium-sudoficy"
)
target_include_directories(gellium_settings_network_backend PUBLIC
	"${CMAKE_CURRENT_SOURCE_DIR}/tabs/network"
	"${CMAKE_SOURCE_DIR}/src/core"
)
target_link_libraries(gellium_settings_network_backend PUBLIC
	corban_base
)
target_compile_options(gellium_settings_network_backend PRIVATE
	-Wall
	-Wextra
	${GELLIUM_OPT_FLAG}
)

add_executable(gellium-settings
	main.c
	window/veilSettings.c
	window/veilSettingsSearch.c
	window/veilSettingsIcon.c
	window/veilSettingsWindow.c
	window/veilSettingsDrag.c
	system/veilSettingsSystemInfo.c
	system/veilSettingsKeyboardData.c
	tabs/appearance/veilSettingsUiHelpers.c
	tabs/appearance/veilSettingsAppearance.c
	tabs/appearance/veilSettingsWallpaper.c
	tabs/appearance/veilSettingsWallpaperPicker.c
	tabs/appearance/veilSettingsDock.c
	tabs/appearance/veilSettingsWindows.c
	tabs/appearance/veilSettingsCursor.c
	tabs/displays/veilSettingsDisplays.c
	tabs/displays/veilSettingsDisplaysInput.c
	tabs/displays/veilSettingsDisplayCanvas.c
	tabs/displays/veilSettingsDisplayMenus.c
	tabs/keyboard/veilSettingsShortcuts.c
	tabs/keyboard/veilSettingsShortcutsInput.c
	tabs/keyboard/veilSettingsKeyboard.c
	tabs/keyboard/veilSettingsKeyboardInput.c
	tabs/keyboard/veilSettingsKeyboardModals.c
	tabs/general/veilSettingsLanguage.c
	tabs/general/veilSettingsPower.c
	tabs/general/veilSettingsAbout.c
	tabs/general/veilSettingsAboutText.c
	tabs/sound/veilSettingsSound.c
	tabs/sound/veilSettingsSoundInput.c
	tabs/network/veilSettingsNetwork.c
	tabs/network/veilSettingsNetworkInput.c
)
target_compile_definitions(gellium-settings PRIVATE
	GELLIUM_LANGUAGE_DIR="${CMAKE_INSTALL_FULL_DATADIR}/gellium/language"
	GELLIUM_SOURCE_LANGUAGE_DIR="${CMAKE_SOURCE_DIR}/data/language"
	GELLIUM_ICONS_DIR="${CMAKE_INSTALL_FULL_DATADIR}/gellium/icons"
	GELLIUM_SOURCE_ICONS_DIR="${CMAKE_SOURCE_DIR}/data/icons"
	GELLIUM_CANOPENER_BIN="${CMAKE_INSTALL_FULL_BINDIR}/gellium-canopener"
	GELLIUM_CANOPENER_BUILD_BIN="${CMAKE_BINARY_DIR}/gellium-canopener"
	GELLIUM_SUDOFICY_BIN="${CMAKE_INSTALL_FULL_BINDIR}/gellium-sudoficy"
	GELLIUM_SUDOFICY_BUILD_BIN="${CMAKE_BINARY_DIR}/gellium-sudoficy"
)
target_include_directories(gellium-settings PRIVATE
	"${CMAKE_CURRENT_SOURCE_DIR}"
	"${CMAKE_CURRENT_SOURCE_DIR}/window"
	"${CMAKE_CURRENT_SOURCE_DIR}/system"
	"${CMAKE_CURRENT_SOURCE_DIR}/tabs/appearance"
	"${CMAKE_CURRENT_SOURCE_DIR}/tabs/displays"
	"${CMAKE_CURRENT_SOURCE_DIR}/tabs/keyboard"
	"${CMAKE_CURRENT_SOURCE_DIR}/tabs/general"
	"${CMAKE_CURRENT_SOURCE_DIR}/tabs/sound"
	"${CMAKE_CURRENT_SOURCE_DIR}/tabs/network"
	"${CMAKE_CURRENT_BINARY_DIR}"
)
target_link_libraries(gellium-settings PRIVATE
	gellium_de_services
	gellium_settings_network_backend
	pthread
)
target_compile_options(gellium-settings PRIVATE
	-Wall
	-Wextra
	-Wno-unused-parameter
	${GELLIUM_OPT_FLAG}
)
