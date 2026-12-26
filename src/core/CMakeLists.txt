set(UI_VERT_SPV "${CMAKE_CURRENT_BINARY_DIR}/ui_vert.spv")
set(UI_FRAG_SPV "${CMAKE_CURRENT_BINARY_DIR}/ui_frag.spv")
set(UI_SHADERS_HDR "${CMAKE_CURRENT_BINARY_DIR}/ui_shaders_spv.h")

add_custom_command(
	OUTPUT "${UI_VERT_SPV}"
	COMMAND "${GLSLC}" -O "${CMAKE_CURRENT_SOURCE_DIR}/renderer/shaders/ui.vert" -o "${UI_VERT_SPV}"
	DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/renderer/shaders/ui.vert"
	COMMENT "Compiling ui.vert to SPIR-V"
)

add_custom_command(
	OUTPUT "${UI_FRAG_SPV}"
	COMMAND "${GLSLC}" -O "${CMAKE_CURRENT_SOURCE_DIR}/renderer/shaders/ui.frag" -o "${UI_FRAG_SPV}"
	DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/renderer/shaders/ui.frag"
	COMMENT "Compiling ui.frag to SPIR-V"
)

add_custom_command(
	OUTPUT "${UI_SHADERS_HDR}"
	COMMAND "${CMAKE_COMMAND}"
		"-DINPUT_VERT=${UI_VERT_SPV}"
		"-DINPUT_FRAG=${UI_FRAG_SPV}"
		"-DOUTPUT_HEADER=${UI_SHADERS_HDR}"
		-P "${CMAKE_SOURCE_DIR}/cmake/EmbedSpv.cmake"
	DEPENDS "${UI_VERT_SPV}" "${UI_FRAG_SPV}" "${CMAKE_SOURCE_DIR}/cmake/EmbedSpv.cmake"
	COMMENT "Embedding SPIR-V shaders into ui_shaders_spv.h"
)

add_custom_target(corban_shaders DEPENDS "${UI_SHADERS_HDR}")

add_library(corban_base STATIC
	state/veilConfig.c
	state/veilConfigInput.c
	state/veilPlaces.c
	state/veilTokens.c
	utils/veilAnim.c
	utils/veilEventBus.c
	utils/veilExec.c
	utils/veilLog.c
	utils/veilRootExec.c
	utils/veilWatchdog.c
)
target_include_directories(corban_base PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(corban_base PUBLIC m)
target_compile_options(corban_base PRIVATE -Wall -Wextra -Wno-unused-parameter ${GELLIUM_OPT_FLAG})

add_library(corban_canvas STATIC
	renderer/veilCanvas.c
	renderer/veilFont.c
	renderer/veilImage.c
)
target_include_directories(corban_canvas PUBLIC
	${FREETYPE_INCLUDE_DIRS}
	${FONTCONFIG_INCLUDE_DIRS}
	${PNG_INCLUDE_DIRS}
	${JPEG_INCLUDE_DIRS}
)
target_link_libraries(corban_canvas PUBLIC
	corban_base
	${FREETYPE_LIBRARIES}
	${FONTCONFIG_LIBRARIES}
	${PNG_LIBRARIES}
	${JPEG_LIBRARIES}
)
target_compile_options(corban_canvas PRIVATE -Wall -Wextra -Wno-unused-parameter ${GELLIUM_OPT_FLAG})

add_library(corban_renderer STATIC
	renderer/veilRenderer.c
	renderer/veilRendererSoftware.c
	renderer/veilSoftwareRaster.c
	renderer/veilVulkanContext.c
	renderer/veilVulkanPipeline.c
	renderer/veilVulkanTarget.c
	renderer/veilVulkanTargetSwapchain.c
)
add_dependencies(corban_renderer corban_shaders)
target_include_directories(corban_renderer PUBLIC
	"${CMAKE_CURRENT_BINARY_DIR}"
	${X11_INCLUDE_DIRS}
	${XEXT_INCLUDE_DIRS}
	${VULKAN_INCLUDE_DIRS}
)
target_link_libraries(corban_renderer PUBLIC
	corban_canvas
	${X11_LIBRARIES}
	${XEXT_LIBRARIES}
	${VULKAN_LIBRARIES}
)
target_compile_options(corban_renderer PRIVATE -Wall -Wextra -Wno-unused-parameter ${GELLIUM_OPT_FLAG})
