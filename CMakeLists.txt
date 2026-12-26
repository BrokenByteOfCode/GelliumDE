cmake_minimum_required(VERSION 3.20)
project(GelliumDE VERSION 0.1.1 LANGUAGES C)

set(GELLIUM_BUILD_TYPE "${CMAKE_BUILD_TYPE}")
if(NOT GELLIUM_BUILD_TYPE)
	set(GELLIUM_BUILD_TYPE "Default")
endif()
set(GELLIUM_COMPILER "${CMAKE_C_COMPILER_ID} ${CMAKE_C_COMPILER_VERSION}")
set(GELLIUM_GIT_COMMIT "")
find_package(Git QUIET)
if(GIT_FOUND AND EXISTS "${CMAKE_SOURCE_DIR}/.git")
	execute_process(
		COMMAND "${GIT_EXECUTABLE}" -C "${CMAKE_SOURCE_DIR}" rev-parse --short HEAD
		RESULT_VARIABLE _gelliumGitResult
		OUTPUT_VARIABLE _gelliumGitCommit
		ERROR_QUIET
		OUTPUT_STRIP_TRAILING_WHITESPACE
	)
	if(_gelliumGitResult EQUAL 0)
		set(GELLIUM_GIT_COMMIT "${_gelliumGitCommit}")
	endif()
endif()

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_INSTALL_RPATH "$ORIGIN/../lib")
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")

include(GNUInstallDirs)

enable_testing()

option(GELLIUM_SIZE_OPT "Optimize for binary size: -Os, LTO, gc-sections, strip" OFF)
option(GELLIUM_NO_UNWIND "Drop unwind tables (smaller, no backtraces)" OFF)

set(GELLIUM_OPT_FLAG -O2)
if(GELLIUM_SIZE_OPT)
	set(GELLIUM_OPT_FLAG -Os)
	set(CMAKE_INTERPROCEDURAL_OPTIMIZATION ON)
	add_compile_options(-ffunction-sections -fdata-sections)
	add_link_options(-Wl,--gc-sections -Wl,--as-needed -Wl,-s)
endif()
if(GELLIUM_NO_UNWIND)
	add_compile_options(-fno-asynchronous-unwind-tables -fno-unwind-tables)
endif()

find_package(PkgConfig REQUIRED)
find_program(GLSLC NAMES glslc REQUIRED)

pkg_check_modules(X11 REQUIRED x11)
pkg_check_modules(XEXT REQUIRED xext)
pkg_check_modules(XRANDR REQUIRED xrandr)
pkg_check_modules(XRENDER REQUIRED xrender)
pkg_check_modules(XFIXES REQUIRED xfixes)
pkg_check_modules(XCOMPOSITE REQUIRED xcomposite)
pkg_check_modules(XDAMAGE REQUIRED xdamage)
pkg_check_modules(X11_XCB REQUIRED x11-xcb)
pkg_check_modules(XCB REQUIRED xcb)
pkg_check_modules(XCB_DRI3 REQUIRED xcb-dri3)
pkg_check_modules(VULKAN REQUIRED vulkan)
pkg_check_modules(GL REQUIRED gl)
pkg_check_modules(FREETYPE REQUIRED freetype2)
pkg_check_modules(FONTCONFIG REQUIRED fontconfig)
pkg_check_modules(PNG REQUIRED libpng)
pkg_check_modules(JPEG REQUIRED libjpeg)
pkg_check_modules(DBUS REQUIRED dbus-1)

add_subdirectory(src/core)
add_subdirectory(src/corban)
add_subdirectory(src/handler)
add_subdirectory(src/wm)
add_subdirectory(src/de)
add_subdirectory(src/apps)
add_subdirectory(src/ctl)
add_subdirectory(src/watchdog)
add_subdirectory(tests)
