add_executable(gellium-urenium
	main.c
	veilUrenium.c
	veilUreniumLayout.c
	veilUreniumRender.c
	"${CMAKE_SOURCE_DIR}/src/de/services/apps/veilApps.c"
	"${CMAKE_SOURCE_DIR}/src/de/services/media/veilMedia.c"
)
target_include_directories(gellium-urenium PRIVATE
	"${CMAKE_CURRENT_SOURCE_DIR}"
	"${CMAKE_SOURCE_DIR}/src/de"
	${DBUS_INCLUDE_DIRS}
)
target_link_libraries(gellium-urenium PRIVATE
	gellium_de_services
	${DBUS_LIBRARIES}
)
target_compile_options(gellium-urenium PRIVATE
	-Wall
	-Wextra
	-Wno-unused-parameter
	${GELLIUM_OPT_FLAG}
)
