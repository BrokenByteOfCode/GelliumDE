add_library(corban SHARED
	ui/corbanI18n.c
	ui/corbanColor.c
	ui/veilUiPrimitives.c
	ui/veilUiFlags.c
	ui/veilUiIcons.c
	ui/veilUiLogo.c
	ui/veilUiControls.c
	ui/veilUiDropdown.c
	ui/veilUiFileBrowser.c
	ui/veilUiFileIcons.c
	ui/veilUiMenu.c
	ui/veilUiMenuRender.c
	ui/veilUiRibbon.c
	ui/veilUiRibbonProto.c
	ui/veilUiInput.c
	ui/veilUiInputText.c
	ui/veilUiInputRender.c
)
set_target_properties(corban PROPERTIES
	VERSION ${PROJECT_VERSION}
	SOVERSION 0
)
target_compile_definitions(corban PRIVATE
	GELLIUM_ICONS_DIR="${CMAKE_INSTALL_FULL_DATADIR}/gellium/icons"
	GELLIUM_SOURCE_ICONS_DIR="${CMAKE_SOURCE_DIR}/data/icons"
)
target_include_directories(corban PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(corban PUBLIC corban_canvas)
target_compile_options(corban PRIVATE -Wall -Wextra -Wno-unused-parameter ${GELLIUM_OPT_FLAG})

add_library(corban_x11 SHARED
	ui/x11/veilUiInputX11.c
	ui/x11/veilUiRibbonX11.c
)
set_target_properties(corban_x11 PROPERTIES
	VERSION ${PROJECT_VERSION}
	SOVERSION 0
)
target_include_directories(corban_x11 PUBLIC
	"${CMAKE_CURRENT_SOURCE_DIR}"
	${X11_INCLUDE_DIRS}
)
target_link_libraries(corban_x11 PUBLIC
	corban
	${X11_LIBRARIES}
)
target_compile_options(corban_x11 PRIVATE -Wall -Wextra -Wno-unused-parameter ${GELLIUM_OPT_FLAG})

configure_file(
	"${CMAKE_CURRENT_SOURCE_DIR}/corban.pc.in"
	"${CMAKE_CURRENT_BINARY_DIR}/corban.pc"
	@ONLY
)

install(TARGETS corban corban_x11
	LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
)
install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/ui"
	DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/corban"
	FILES_MATCHING PATTERN "*.h"
)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/corban.pc"
	DESTINATION "${CMAKE_INSTALL_LIBDIR}/pkgconfig"
)
install(DIRECTORY "${CMAKE_SOURCE_DIR}/data/language/"
	DESTINATION "${CMAKE_INSTALL_DATADIR}/gellium/language"
)
install(DIRECTORY "${CMAKE_SOURCE_DIR}/data/icons/"
	DESTINATION "${CMAKE_INSTALL_DATADIR}/gellium/icons"
)
