add_library(handler_core STATIC
	core/handlerPhysics.c
	core/handlerPayload.c
	core/handlerSession.c
)
target_include_directories(handler_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(handler_core PUBLIC corban_base m)
target_compile_options(handler_core PRIVATE -Wall -Wextra -Wno-unused-parameter ${GELLIUM_OPT_FLAG})

add_library(handler STATIC
	ui/handlerPreview.c
	x11/handlerXdnd.c
)
target_include_directories(handler PUBLIC
	"${CMAKE_CURRENT_SOURCE_DIR}"
	${X11_INCLUDE_DIRS}
	${XFIXES_INCLUDE_DIRS}
)
target_link_libraries(handler PUBLIC
	handler_core
	corban
	corban_renderer
	${X11_LIBRARIES}
	${XFIXES_LIBRARIES}
)
target_compile_options(handler PRIVATE -Wall -Wextra -Wno-unused-parameter ${GELLIUM_OPT_FLAG})
