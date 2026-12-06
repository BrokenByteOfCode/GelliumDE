add_executable(gellium-ctl ctl.c)
target_compile_options(gellium-ctl PRIVATE -Wall -Wextra ${GELLIUM_OPT_FLAG})
