add_executable(gellium-ctl ctl.c)
target_link_libraries(gellium-ctl PRIVATE corban_base)
target_compile_options(gellium-ctl PRIVATE -Wall -Wextra ${GELLIUM_OPT_FLAG})
