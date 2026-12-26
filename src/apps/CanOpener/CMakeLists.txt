add_library(gellium_canopener_core STATIC
	core/canOpenerCore.c
	core/canOpenerFilter.c
)
target_include_directories(gellium_canopener_core PUBLIC
	"${CMAKE_CURRENT_SOURCE_DIR}"
	"${CMAKE_CURRENT_SOURCE_DIR}/core"
	"${CMAKE_SOURCE_DIR}/src/core"
)
target_link_libraries(gellium_canopener_core PUBLIC
	corban_base
)
target_compile_options(gellium_canopener_core PRIVATE
	-Wall
	-Wextra
	-Wno-unused-parameter
	${GELLIUM_OPT_FLAG}
)

add_executable(gellium-canopener
	main.c
	ui/canOpenerRender.c
	ui/canOpenerMenu.c
	input/canOpenerWindow.c
	input/canOpenerActions.c
	input/canOpenerInput.c
)
target_include_directories(gellium-canopener PRIVATE
	"${CMAKE_CURRENT_SOURCE_DIR}"
	"${CMAKE_CURRENT_SOURCE_DIR}/core"
	"${CMAKE_CURRENT_SOURCE_DIR}/ui"
	"${CMAKE_CURRENT_SOURCE_DIR}/input"
)
target_link_libraries(gellium-canopener PRIVATE
	gellium_de_services
	gellium_canopener_core
)
target_compile_options(gellium-canopener PRIVATE
	-Wall
	-Wextra
	-Wno-unused-parameter
	${GELLIUM_OPT_FLAG}
)
