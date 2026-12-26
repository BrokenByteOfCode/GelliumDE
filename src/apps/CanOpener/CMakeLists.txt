add_executable(gellium-canopener
	main.c
	core/canOpenerCore.c
	core/canOpenerFilter.c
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
)
target_compile_options(gellium-canopener PRIVATE
	-Wall
	-Wextra
	-Wno-unused-parameter
	${GELLIUM_OPT_FLAG}
)
