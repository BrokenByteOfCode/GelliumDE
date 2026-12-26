add_executable(test_wm_layout
	unit/testWmLayout.c
)
target_link_libraries(test_wm_layout PRIVATE gellium_wm_layout)
target_compile_options(test_wm_layout PRIVATE -Wall -Wextra ${GELLIUM_OPT_FLAG})
add_test(NAME wm_layout COMMAND test_wm_layout)

add_executable(test_config
	unit/testConfig.c
)
target_link_libraries(test_config PRIVATE corban_base)
target_compile_options(test_config PRIVATE -Wall -Wextra ${GELLIUM_OPT_FLAG})
add_test(NAME config_tokens_anim COMMAND test_config)

add_executable(test_watchdog
	unit/testWatchdog.c
)
target_link_libraries(test_watchdog PRIVATE corban_base)
target_compile_options(test_watchdog PRIVATE -Wall -Wextra ${GELLIUM_OPT_FLAG})
add_test(NAME watchdog COMMAND test_watchdog)

add_executable(test_system_backends
	unit/testSystemBackends.c
)
target_link_libraries(test_system_backends PRIVATE gellium_de_system_backends)
target_compile_options(test_system_backends PRIVATE -Wall -Wextra -Wno-unused-parameter ${GELLIUM_OPT_FLAG})
add_test(NAME system_backends COMMAND test_system_backends)

add_executable(test_autostart
	unit/testAutostart.c
)
target_link_libraries(test_autostart PRIVATE gellium_de_autostart)
target_compile_options(test_autostart PRIVATE -Wall -Wextra -Wno-unused-parameter ${GELLIUM_OPT_FLAG})
add_test(NAME xdg_autostart COMMAND test_autostart)

add_executable(test_display
	unit/testDisplay.c
)
target_link_libraries(test_display PRIVATE gellium_de_display_layout)
target_compile_options(test_display PRIVATE -Wall -Wextra ${GELLIUM_OPT_FLAG})
add_test(NAME display_layout COMMAND test_display)

add_executable(test_renderer
	unit/testRenderer.c
)
target_link_libraries(test_renderer PRIVATE corban_renderer)
target_compile_options(test_renderer PRIVATE -Wall -Wextra ${GELLIUM_OPT_FLAG})
add_test(NAME renderer COMMAND test_renderer)

add_executable(test_ui
	unit/testUi.c
)
target_link_libraries(test_ui PRIVATE corban)
target_compile_options(test_ui PRIVATE -Wall -Wextra ${GELLIUM_OPT_FLAG})
add_test(NAME ui_module COMMAND test_ui)

add_executable(test_handler
	unit/testHandler.c
)
target_link_libraries(test_handler PRIVATE handler_core)
target_compile_options(test_handler PRIVATE -Wall -Wextra ${GELLIUM_OPT_FLAG})
add_test(NAME handler_core COMMAND test_handler)

add_executable(test_network_settings
	unit/testNetworkSettings.c
)
target_link_libraries(test_network_settings PRIVATE gellium_settings_network_backend)
target_compile_options(test_network_settings PRIVATE -Wall -Wextra ${GELLIUM_OPT_FLAG})
add_test(NAME network_settings_parsers COMMAND test_network_settings)

add_executable(test_i18n
	unit/testI18n.c
)
target_link_libraries(test_i18n PRIVATE corban)
target_compile_options(test_i18n PRIVATE -Wall -Wextra ${GELLIUM_OPT_FLAG})
add_test(NAME i18n_fallback COMMAND test_i18n)

add_executable(test_tray
	unit/testTray.c
)
target_link_libraries(test_tray PRIVATE
	corban
)
target_compile_options(test_tray PRIVATE -Wall -Wextra -Wno-unused-parameter ${GELLIUM_OPT_FLAG})
add_test(NAME tray_monochrome COMMAND test_tray)

add_executable(test_comp
	unit/testComp.c
)
target_link_libraries(test_comp PRIVATE gellium_wm_comp_backends)
target_compile_options(test_comp PRIVATE -Wall -Wextra -Wno-unused-parameter ${GELLIUM_OPT_FLAG})
add_test(NAME compositor COMMAND test_comp)

add_executable(test_snap_preview
	unit/testSnapPreview.c
)
target_link_libraries(test_snap_preview PRIVATE gellium_wm_snap_preview)
target_compile_options(test_snap_preview PRIVATE -Wall -Wextra -Wno-unused-parameter ${GELLIUM_OPT_FLAG})
add_test(NAME snap_preview COMMAND test_snap_preview)

add_executable(test_canopener
	unit/testCanOpener.c
)
target_link_libraries(test_canopener PRIVATE gellium_canopener_core)
target_compile_options(test_canopener PRIVATE -Wall -Wextra -Wno-unused-parameter ${GELLIUM_OPT_FLAG})
add_test(NAME canopener_core COMMAND test_canopener)

add_executable(test_file_manager
	unit/testFileManager.c
)
target_link_libraries(test_file_manager PRIVATE
	gellium_file_manager_core
	gellium_canopener_core
)
target_compile_options(test_file_manager PRIVATE -Wall -Wextra -Wno-unused-parameter ${GELLIUM_OPT_FLAG})
add_test(NAME file_manager_core COMMAND test_file_manager)

add_test(
	NAME wm_xephyr_windows
	COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/integration/testWmXephyr.py" "${CMAKE_BINARY_DIR}" --suite windows
)

add_test(
	NAME wm_xephyr_geometry
	COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/integration/testWmXephyr.py" "${CMAKE_BINARY_DIR}" --suite geometry
)

add_test(
	NAME wm_xephyr_lifecycle
	COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/integration/testWmXephyr.py" "${CMAKE_BINARY_DIR}" --suite lifecycle
)

add_custom_target(
	check
	COMMAND "${CMAKE_CTEST_COMMAND}" --output-on-failure --parallel
	WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
)

add_test(
	NAME GelliumMobile
	COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/integration/testGelliumMobile.py" "${CMAKE_BINARY_DIR}"
)

find_program(DBUS_RUN_SESSION NAMES dbus-run-session)
find_program(GDBUS NAMES gdbus)
if(DBUS_RUN_SESSION AND GDBUS)
	add_test(
		NAME portal_settings
		COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/integration/testPortalSettings.py" "$<TARGET_FILE:gellium-portal>"
	)
	add_test(
		NAME portal_file_chooser
		COMMAND python3 "${CMAKE_CURRENT_SOURCE_DIR}/integration/testPortalFileChooser.py" "$<TARGET_FILE:gellium-portal>"
	)
endif()
