file(READ "${INPUT_VERT}" VERT_HEX HEX)
file(READ "${INPUT_FRAG}" FRAG_HEX HEX)

function(hex_to_u32_array HEX_STR VAR_NAME OUT_VAR)
	string(LENGTH "${HEX_STR}" HEX_LEN)
	math(EXPR WORD_COUNT "${HEX_LEN} / 8")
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

hex_to_u32_array("${VERT_HEX}" "kUiVertSpv" VERT_ARR)
hex_to_u32_array("${FRAG_HEX}" "kUiFragSpv" FRAG_ARR)

file(WRITE "${OUTPUT_HEADER}"
"#ifndef VEIL_UI_SHADERS_SPV_H\n"
"#define VEIL_UI_SHADERS_SPV_H\n\n"
"#include <stdint.h>\n\n"
"${VERT_ARR}\n"
"${FRAG_ARR}\n"
"#endif\n"
)
