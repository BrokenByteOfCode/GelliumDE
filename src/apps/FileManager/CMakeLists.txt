add_executable(gellium-file-manager
	main.c
	core/fileManagerCore.c
	core/fileManagerOps.c
	core/fileManagerAutocomplete.c
	core/fileManagerInfo.c
	ui/fileManagerIcon.c
	ui/fileManagerLayout.c
	ui/fileManagerRender.c
	ui/fileManagerRenderList.c
	ui/fileManagerPrompts.c
	ui/fileManagerMenu.c
	ui/fileManagerRibbon.c
	ui/fileManagerInfoModal.c
	input/fileManagerActions.c
	input/fileManagerDrag.c
	input/fileManagerWindow.c
	input/fileManagerInput.c
)
target_include_directories(gellium-file-manager PRIVATE
	"${CMAKE_CURRENT_SOURCE_DIR}"
	"${CMAKE_CURRENT_SOURCE_DIR}/core"
	"${CMAKE_CURRENT_SOURCE_DIR}/ui"
	"${CMAKE_CURRENT_SOURCE_DIR}/input"
)
target_link_libraries(gellium-file-manager PRIVATE
	gellium_de_services
	pthread
)
target_compile_options(gellium-file-manager PRIVATE
	-Wall
	-Wextra
	-Wno-unused-parameter
	${GELLIUM_OPT_FLAG}
)
