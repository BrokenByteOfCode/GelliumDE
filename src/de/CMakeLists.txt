add_library(gellium_de_services STATIC
	state/veilState.c
	services/x11/veilX11.c
	services/x11/veilX11Query.c
	services/display/veilDisplay.c
	services/display/veilDisplayRandr.c
	services/power/veilPower.c
	services/system/veilAudioBackend.c
	services/system/veilAudioManager.c
	services/system/veilAudioMixer.c
	services/system/veilAudioMixerParse.c
	services/wallpaper/veilWallpaper.c
	services/wallpaper/veilWallpaperRender.c
	services/wallpaper/veilWallpaperWorker.c
	services/theme/veilKeysSync.c
)
target_compile_definitions(gellium_de_services PUBLIC
	GELLIUM_LANGUAGE_DIR="${CMAKE_INSTALL_FULL_DATADIR}/gellium/language"
	GELLIUM_SOURCE_LANGUAGE_DIR="${CMAKE_SOURCE_DIR}/data/language"
)
target_include_directories(gellium_de_services PUBLIC
	"${CMAKE_CURRENT_SOURCE_DIR}"
	${XRANDR_INCLUDE_DIRS}
	${XRENDER_INCLUDE_DIRS}
	${XFIXES_INCLUDE_DIRS}
	${XCOMPOSITE_INCLUDE_DIRS}
)
target_link_libraries(gellium_de_services PUBLIC
	corban_renderer
	corban_x11
	handler
	${XRANDR_LIBRARIES}
	${XRENDER_LIBRARIES}
	${XFIXES_LIBRARIES}
	${XCOMPOSITE_LIBRARIES}
	pthread
)
target_compile_options(gellium_de_services PRIVATE
	-Wall
	-Wextra
	-Wno-unused-parameter
	${GELLIUM_OPT_FLAG}
)

add_executable(gellium-shell
	main.c
	ipc/veilIpcCommands.c
	services/apps/veilApps.c
	services/autostart/veilAutostart.c
	services/media/veilMedia.c
	services/system/veilSystem.c
	services/system/veilNetworkBackend.c
	services/system/veilKeyboard.c
	services/notify/veilNotifyService.c
	services/theme/veilThemeSync.c
	services/tray/veilTray.c
	services/snap/veilSnap.c
	services/snap/veilSnapPreview.c
	components/bar/veilBar.c
	components/bar/veilBarRender.c
	components/boot/veilBoot.c
	components/dock/veilDock.c
	components/dock/veilDockMenu.c
	components/dock/veilDockRender.c
	components/dock/veilDockItems.c
	components/home/veilMobileHome.c
	components/launcher/veilLauncher.c
	components/control/veilControl.c
	components/notify/veilNotify.c
	components/osd/veilOsd.c
	components/osd/veilOsdRender.c
	components/layout/veilLayoutOverlay.c
	components/perf/veilPerfHud.c
	components/switcher/veilSwitcher.c
	components/switcher/veilThumb.c
)
target_compile_definitions(gellium-shell PRIVATE
	GELLIUM_LANGUAGE_DIR="${CMAKE_INSTALL_FULL_DATADIR}/gellium/language"
	GELLIUM_SOURCE_LANGUAGE_DIR="${CMAKE_SOURCE_DIR}/data/language"
)

target_include_directories(gellium-shell PRIVATE
	"${CMAKE_CURRENT_SOURCE_DIR}"
	${XDAMAGE_INCLUDE_DIRS}
	${DBUS_INCLUDE_DIRS}
)

target_link_libraries(gellium-shell PRIVATE
	gellium_de_services
	${XDAMAGE_LIBRARIES}
	${DBUS_LIBRARIES}
	pthread
)

target_compile_options(gellium-shell PRIVATE
	-Wall
	-Wextra
	-Wno-unused-parameter
	${GELLIUM_OPT_FLAG}
)

add_executable(gellium-portal
	services/portal/veilPortalSettings.c
	services/portal/veilPortalFileChooser.c
)
target_compile_definitions(gellium-portal PRIVATE
	GELLIUM_CANOPENER_BIN="${CMAKE_INSTALL_FULL_BINDIR}/gellium-canopener"
)
target_include_directories(gellium-portal PRIVATE
	"${CMAKE_CURRENT_SOURCE_DIR}/../core"
	${DBUS_INCLUDE_DIRS}
)
target_link_libraries(gellium-portal PRIVATE
	corban_base
	${DBUS_LIBRARIES}
)
target_compile_options(gellium-portal PRIVATE
	-Wall
	-Wextra
	-Wno-unused-parameter
	${GELLIUM_OPT_FLAG}
)
