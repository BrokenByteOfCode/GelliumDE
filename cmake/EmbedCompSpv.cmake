file(READ "${INPUT_VERT}" VERT_HEX HEX)
file(READ "${INPUT_WINDOW}" WIN_HEX HEX)
file(READ "${INPUT_SHADOW}" SHADOW_HEX HEX)
file(READ "${INPUT_BLUR_DOWN}" BDOWN_HEX HEX)
file(READ "${INPUT_BLUR_UP}" BUP_HEX HEX)

function(hex_to_u32_array HEX_STR VAR_NAME OUT_VAR)
	string(LENGTH "${HEX_STR}" HEX_LEN)
	set(LINES "static const uint32_t ${VAR_NAME}[] =\n{\n")
	set(IDX 0)
	set(ROW "\t")
	set(COL 0)
	while(IDX LESS HEX_LEN)
		string(SUBSTRING "${HEX_STR}" ${IDX} 2 B0)
		math(EXPR I1 "${IDX} + 2")
		string(SUBSTRING "${HEX_STR}" ${I1} 2 B1)
		math(EXPR I2 "${IDX} + 4")
		string(SUBSTRING "${HEX_STR}" ${I2} 2 B2)
		math(EXPR I3 "${IDX} + 6")
		string(SUBSTRING "${HEX_STR}" ${I3} 2 B3)
		string(APPEND ROW "0x${B3}${B2}${B1}${B0}u, ")
		math(EXPR COL "${COL} + 1")
		if(COL EQUAL 8)
			string(APPEND LINES "${ROW}\n")
			set(ROW "\t")
			set(COL 0)
		endif()
		math(EXPR IDX "${IDX} + 8")
	endwhile()
	if(COL GREATER 0)
		string(APPEND LINES "${ROW}\n")
	endif()
	string(APPEND LINES "};\n")
	set(${OUT_VAR} "${LINES}" PARENT_SCOPE)
endfunction()

hex_to_u32_array("${VERT_HEX}" "kCompVertSpv" VERT_ARR)
hex_to_u32_array("${WIN_HEX}" "kCompWindowFragSpv" WIN_ARR)
hex_to_u32_array("${SHADOW_HEX}" "kCompShadowFragSpv" SHADOW_ARR)
hex_to_u32_array("${BDOWN_HEX}" "kCompBlurDownFragSpv" BDOWN_ARR)
hex_to_u32_array("${BUP_HEX}" "kCompBlurUpFragSpv" BUP_ARR)

file(WRITE "${OUTPUT_HEADER}"
"#ifndef VEIL_COMP_SHADERS_SPV_H\n"
"#define VEIL_COMP_SHADERS_SPV_H\n\n"
"#include <stdint.h>\n\n"
"${VERT_ARR}\n"
"${WIN_ARR}\n"
"${SHADOW_ARR}\n"
"${BDOWN_ARR}\n"
"${BUP_ARR}\n"
"#endif\n"
)
