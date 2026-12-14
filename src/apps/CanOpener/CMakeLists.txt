add_executable(gellium-canopener
	main.c
	canOpenerCore.c
	canOpenerRender.c
	canOpenerActions.c
	canOpenerMenu.c
	canOpenerWindow.c
	canOpenerInput.c
)
target_include_directories(gellium-canopener PRIVATE
	"${CMAKE_CURRENT_SOURCE_DIR}"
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
