add_executable(gellium-sudoficy
	main.c
	sudoficyWindow.c
)
target_include_directories(gellium-sudoficy PRIVATE
	"${CMAKE_CURRENT_SOURCE_DIR}"
)
target_link_libraries(gellium-sudoficy PRIVATE
	gellium_de_services
	pthread
)
target_compile_options(gellium-sudoficy PRIVATE
	-Wall
	-Wextra
	-Wno-unused-parameter
	${GELLIUM_OPT_FLAG}
)
install(TARGETS gellium-sudoficy
	RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
)
