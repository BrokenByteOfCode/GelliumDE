add_executable(gellium-watchdog
	main.c
)
target_link_libraries(gellium-watchdog PRIVATE
	corban_base
)
target_compile_options(gellium-watchdog PRIVATE
	-Wall
	-Wextra
	-Wno-unused-parameter
	${GELLIUM_OPT_FLAG}
)
install(TARGETS gellium-watchdog RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
