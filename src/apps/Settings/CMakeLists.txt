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

add_executable(gellium-settings
	main.c
	veilSettings.c
	veilSettingsIcon.c
	veilSettingsWindow.c
	veilSettingsDrag.c
	veilSettingsAppearance.c
	veilSettingsWallpaper.c
	veilSettingsWallpaperPicker.c
	veilSettingsLanguage.c
	veilSettingsDockWindows.c
	veilSettingsShortcuts.c
	veilSettingsShortcutsInput.c
	veilSettingsCursor.c
	veilSettingsKeyboard.c
	veilSettingsKeyboardData.c
	veilSettingsKeyboardInput.c
	veilSettingsKeyboardModals.c
	veilSettingsDisplays.c
	veilSettingsDisplaysInput.c
	veilSettingsDisplayCanvas.c
	veilSettingsDisplayMenus.c
	veilSettingsPower.c
	veilSettingsAbout.c
	veilSettingsAboutText.c
	veilSettingsSystemInfo.c
)
target_compile_definitions(gellium-settings PRIVATE
	GELLIUM_LANGUAGE_DIR="${CMAKE_INSTALL_FULL_DATADIR}/gellium/language"
	GELLIUM_SOURCE_LANGUAGE_DIR="${CMAKE_SOURCE_DIR}/data/language"
	GELLIUM_ICONS_DIR="${CMAKE_INSTALL_FULL_DATADIR}/gellium/icons"
	GELLIUM_SOURCE_ICONS_DIR="${CMAKE_SOURCE_DIR}/data/icons"
	GELLIUM_CANOPENER_BIN="${CMAKE_INSTALL_FULL_BINDIR}/gellium-canopener"
	GELLIUM_CANOPENER_BUILD_BIN="${CMAKE_BINARY_DIR}/gellium-canopener"
)
target_include_directories(gellium-settings PRIVATE
	"${CMAKE_CURRENT_SOURCE_DIR}"
	"${CMAKE_CURRENT_BINARY_DIR}"
)
target_link_libraries(gellium-settings PRIVATE
	gellium_de_services
)
target_compile_options(gellium-settings PRIVATE
	-Wall
	-Wextra
	-Wno-unused-parameter
	${GELLIUM_OPT_FLAG}
)
