add_library(gellium_file_manager_core STATIC
	core/fileManagerCore.c
	core/fileManagerOps.c
	core/fileManagerAutocomplete.c
	core/fileManagerInfo.c
)
target_include_directories(gellium_file_manager_core PUBLIC
	"${CMAKE_CURRENT_SOURCE_DIR}"
	"${CMAKE_CURRENT_SOURCE_DIR}/core"
	"${CMAKE_SOURCE_DIR}/src/core"
)
target_link_libraries(gellium_file_manager_core PUBLIC
	corban
	pthread
)
target_compile_options(gellium_file_manager_core PRIVATE
	-Wall
	-Wextra
	-Wno-unused-parameter
	${GELLIUM_OPT_FLAG}
)

add_executable(gellium-file-manager
	main.c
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
	gellium_file_manager_core
	pthread
)
target_compile_options(gellium-file-manager PRIVATE
	-Wall
	-Wextra
	-Wno-unused-parameter
	${GELLIUM_OPT_FLAG}
)
