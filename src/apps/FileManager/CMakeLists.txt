add_executable(gellium-file-manager
	main.c
	fileManagerCore.c
	fileManagerOps.c
	fileManagerAutocomplete.c
	fileManagerIcon.c
	fileManagerLayout.c
	fileManagerRender.c
	fileManagerRenderList.c
	fileManagerActions.c
	fileManagerPrompts.c
	fileManagerMenu.c
	fileManagerWindow.c
	fileManagerInput.c
)
target_include_directories(gellium-file-manager PRIVATE
	"${CMAKE_CURRENT_SOURCE_DIR}"
)
target_link_libraries(gellium-file-manager PRIVATE
	gellium_de_services
)
target_compile_options(gellium-file-manager PRIVATE
	-Wall
	-Wextra
	-Wno-unused-parameter
	${GELLIUM_OPT_FLAG}
)
