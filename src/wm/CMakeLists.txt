set(COMP_VERT_SPV "${CMAKE_CURRENT_BINARY_DIR}/comp_vert.spv")
set(COMP_WINDOW_SPV "${CMAKE_CURRENT_BINARY_DIR}/comp_window.spv")
set(COMP_SHADOW_SPV "${CMAKE_CURRENT_BINARY_DIR}/comp_shadow.spv")
set(COMP_BLUR_DOWN_SPV "${CMAKE_CURRENT_BINARY_DIR}/comp_blur_down.spv")
set(COMP_BLUR_UP_SPV "${CMAKE_CURRENT_BINARY_DIR}/comp_blur_up.spv")
set(COMP_SHADERS_HDR "${CMAKE_CURRENT_BINARY_DIR}/comp_shaders_spv.h")

add_custom_command(
	OUTPUT "${COMP_VERT_SPV}"
	COMMAND "${GLSLC}" -O "${CMAKE_CURRENT_SOURCE_DIR}/comp/shaders/comp.vert" -o "${COMP_VERT_SPV}"
	DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/comp/shaders/comp.vert"
	COMMENT "Compiling comp.vert to SPIR-V"
)

add_custom_command(
	OUTPUT "${COMP_WINDOW_SPV}"
	COMMAND "${GLSLC}" -O "${CMAKE_CURRENT_SOURCE_DIR}/comp/shaders/comp_window.frag" -o "${COMP_WINDOW_SPV}"
	DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/comp/shaders/comp_window.frag"
	COMMENT "Compiling comp_window.frag to SPIR-V"
)

add_custom_command(
	OUTPUT "${COMP_SHADOW_SPV}"
	COMMAND "${GLSLC}" -O "${CMAKE_CURRENT_SOURCE_DIR}/comp/shaders/comp_shadow.frag" -o "${COMP_SHADOW_SPV}"
	DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/comp/shaders/comp_shadow.frag"
	COMMENT "Compiling comp_shadow.frag to SPIR-V"
)

add_custom_command(
	OUTPUT "${COMP_BLUR_DOWN_SPV}"
	COMMAND "${GLSLC}" -O "${CMAKE_CURRENT_SOURCE_DIR}/comp/shaders/comp_blur_down.frag" -o "${COMP_BLUR_DOWN_SPV}"
	DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/comp/shaders/comp_blur_down.frag"
	COMMENT "Compiling comp_blur_down.frag to SPIR-V"
)

add_custom_command(
	OUTPUT "${COMP_BLUR_UP_SPV}"
	COMMAND "${GLSLC}" -O "${CMAKE_CURRENT_SOURCE_DIR}/comp/shaders/comp_blur_up.frag" -o "${COMP_BLUR_UP_SPV}"
	DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/comp/shaders/comp_blur_up.frag"
	COMMENT "Compiling comp_blur_up.frag to SPIR-V"
)

add_custom_command(
	OUTPUT "${COMP_SHADERS_HDR}"
	COMMAND "${CMAKE_COMMAND}"
		"-DINPUT_VERT=${COMP_VERT_SPV}"
		"-DINPUT_WINDOW=${COMP_WINDOW_SPV}"
		"-DINPUT_SHADOW=${COMP_SHADOW_SPV}"
		"-DINPUT_BLUR_DOWN=${COMP_BLUR_DOWN_SPV}"
		"-DINPUT_BLUR_UP=${COMP_BLUR_UP_SPV}"
		"-DOUTPUT_HEADER=${COMP_SHADERS_HDR}"
		-P "${CMAKE_SOURCE_DIR}/cmake/EmbedCompSpv.cmake"
	DEPENDS
		"${COMP_VERT_SPV}"
		"${COMP_WINDOW_SPV}"
		"${COMP_SHADOW_SPV}"
		"${COMP_BLUR_DOWN_SPV}"
		"${COMP_BLUR_UP_SPV}"
		"${CMAKE_SOURCE_DIR}/cmake/EmbedCompSpv.cmake"
	COMMENT "Embedding compositor SPIR-V shaders into comp_shaders_spv.h"
)

add_custom_target(comp_shaders DEPENDS "${COMP_SHADERS_HDR}")

add_library(gellium_wm_comp_backends STATIC
	comp/wmCompAnim.c
	comp/wmCompGlx.c
	comp/wmCompGlxRender.c
	comp/wmCompGlxShaders.c
	comp/wmCompVulkan.c
	comp/wmCompVulkanRender.c
	comp/wmCompVulkanShm.c
	comp/wmCompVulkanTargets.c
	comp/wmCompVulkanTex.c
	comp/wmCompSoftware.c
	comp/wmCompSoftwareDraw.c
	comp/wmCompSoftwareRender.c
)
add_dependencies(gellium_wm_comp_backends comp_shaders)
target_include_directories(gellium_wm_comp_backends PUBLIC
	"${CMAKE_SOURCE_DIR}/src"
	"${CMAKE_SOURCE_DIR}/src/core"
	"${CMAKE_SOURCE_DIR}/src/corban"
	"${CMAKE_CURRENT_BINARY_DIR}"
	${X11_INCLUDE_DIRS}
	${XEXT_INCLUDE_DIRS}
	${XCOMPOSITE_INCLUDE_DIRS}
	${XDAMAGE_INCLUDE_DIRS}
	${XFIXES_INCLUDE_DIRS}
	${X11_XCB_INCLUDE_DIRS}
	${XCB_INCLUDE_DIRS}
	${XCB_DRI3_INCLUDE_DIRS}
	${VULKAN_INCLUDE_DIRS}
	${GL_INCLUDE_DIRS}
)
target_link_libraries(gellium_wm_comp_backends PUBLIC
	${X11_LIBRARIES}
	${XEXT_LIBRARIES}
	${XCOMPOSITE_LIBRARIES}
	${XDAMAGE_LIBRARIES}
	${XFIXES_LIBRARIES}
	${X11_XCB_LIBRARIES}
	${XCB_LIBRARIES}
	${XCB_DRI3_LIBRARIES}
	${VULKAN_LIBRARIES}
	${GL_LIBRARIES}
	m
)
target_compile_options(gellium_wm_comp_backends PRIVATE -Wall -Wextra -Wno-unused-parameter ${GELLIUM_OPT_FLAG})

add_library(gellium_wm_layout STATIC
	wmLayout.c
)
target_include_directories(gellium_wm_layout PUBLIC
	"${CMAKE_SOURCE_DIR}/src"
	"${CMAKE_SOURCE_DIR}/src/core"
	"${CMAKE_SOURCE_DIR}/src/corban"
	${X11_INCLUDE_DIRS}
)
target_compile_options(gellium_wm_layout PRIVATE -Wall -Wextra -Wno-unused-parameter ${GELLIUM_OPT_FLAG})

add_library(gellium_wm_snap_preview STATIC
	wmSnapPreview.c
)
target_include_directories(gellium_wm_snap_preview PUBLIC
	${XFIXES_INCLUDE_DIRS}
)
target_link_libraries(gellium_wm_snap_preview PUBLIC
	gellium_wm_layout
	corban_renderer
	${X11_LIBRARIES}
	${XFIXES_LIBRARIES}
	m
)
target_compile_options(gellium_wm_snap_preview PRIVATE -Wall -Wextra -Wno-unused-parameter ${GELLIUM_OPT_FLAG})

add_executable(gellium-wm
	wmMain.c
	wmEwmh.c
	wmFrame.c
	wmClient.c
	wmClientManage.c
	wmActions.c
	wmInput.c
	wmInputEvents.c
	wmKeys.c
	comp/wmCompCore.c
	comp/wmCompEvents.c
	comp/wmCompFrame.c
	comp/wmCompRules.c
	comp/wmCompSync.c
)
target_include_directories(gellium-wm PRIVATE
	"${CMAKE_SOURCE_DIR}/src"
	${XRANDR_INCLUDE_DIRS}
)
target_link_libraries(gellium-wm PRIVATE
	gellium_wm_snap_preview
	gellium_wm_layout
	gellium_wm_comp_backends
	corban_renderer
	corban
	${XRANDR_LIBRARIES}
)
target_compile_options(gellium-wm PRIVATE -Wall -Wextra -Wno-unused-parameter ${GELLIUM_OPT_FLAG})
