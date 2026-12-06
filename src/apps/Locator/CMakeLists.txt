add_executable(gellium-locator
	main.c
	veilLocator.c
	"${CMAKE_SOURCE_DIR}/src/de/services/apps/veilApps.c"
)
target_include_directories(gellium-locator PRIVATE
	"${CMAKE_CURRENT_SOURCE_DIR}"
	"${CMAKE_SOURCE_DIR}/src/de"
)
target_link_libraries(gellium-locator PRIVATE
	gellium_de_services
)
target_compile_options(gellium-locator PRIVATE
	-Wall
	-Wextra
	-Wno-unused-parameter
	${GELLIUM_OPT_FLAG}
)
