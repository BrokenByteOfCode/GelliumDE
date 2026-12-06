function(gellium_about_c_string INPUT OUTPUT)
	string(REPLACE "\r" "" _text "${INPUT}")
	string(REPLACE "\\" "\\\\" _text "${_text}")
	string(REPLACE "\"" "\\\"" _text "${_text}")
	string(REPLACE "\n" "\\n\"\n\t\"" _text "${_text}")
	set(${OUTPUT} "\"${_text}\"" PARENT_SCOPE)
endfunction()

function(gellium_generate_about OUTPUT MANIFEST SOURCE_ROOT VERSION BUILD_TYPE COMPILER COMMIT)
	if(NOT EXISTS "${MANIFEST}")
		message(FATAL_ERROR "About license manifest not found: ${MANIFEST}")
	endif()

	gellium_about_c_string("${VERSION}" _versionLiteral)
	gellium_about_c_string("${BUILD_TYPE}" _buildTypeLiteral)
	gellium_about_c_string("${COMPILER}" _compilerLiteral)
	gellium_about_c_string("${COMMIT}" _commitLiteral)

	string(CONCAT _header
"#ifndef VEIL_ABOUT_INFO_H\n"
"#define VEIL_ABOUT_INFO_H\n"
"\n"
"typedef struct\n"
"{\n"
"\tconst char *name;\n"
"\tconst char *spdx;\n"
"\tconst char *text;\n"
"} VeilAboutLicense;\n"
"\n"
"static const char kAboutVersion[] = ${_versionLiteral};\n"
"static const char kAboutBuildType[] = ${_buildTypeLiteral};\n"
"static const char kAboutCompiler[] = ${_compilerLiteral};\n"
"static const char kAboutBuildDate[] = __DATE__ \" \" __TIME__;\n"
"static const char kAboutCommit[] = ${_commitLiteral};\n"
"\n"
"static const VeilAboutLicense kAboutLicenses[] =\n"
"{\n"
	)

	set(_licenseCount 0)
	set(_configureDepends "${MANIFEST}")
	file(STRINGS "${MANIFEST}" _manifestLines)
	foreach(_line IN LISTS _manifestLines)
		if(_line MATCHES "^[ \t]*(#.*)?$")
			continue()
		endif()

		string(REPLACE "|" ";" _fields "${_line}")
		list(LENGTH _fields _fieldCount)
		if(NOT _fieldCount EQUAL 3)
			message(FATAL_ERROR "Malformed license manifest line: ${_line}")
		endif()

		list(GET _fields 0 _name)
		list(GET _fields 1 _spdx)
		list(GET _fields 2 _relativePath)
		set(_licensePath "${SOURCE_ROOT}/${_relativePath}")
		if(NOT EXISTS "${_licensePath}")
			message(FATAL_ERROR "License text not found: ${_licensePath}")
		endif()

		file(READ "${_licensePath}" _licenseText)
		gellium_about_c_string("${_name}" _nameLiteral)
		gellium_about_c_string("${_spdx}" _spdxLiteral)
		gellium_about_c_string("${_licenseText}" _textLiteral)

		string(APPEND _header "\t{ ${_nameLiteral}, ${_spdxLiteral},\n\t\t${_textLiteral} },\n")
		math(EXPR _licenseCount "${_licenseCount} + 1")
		list(APPEND _configureDepends "${_licensePath}")
	endforeach()

	string(APPEND _header
"};\n"
"\n"
"static const int kAboutLicenseCount = ${_licenseCount};\n"
"\n"
"#endif\n"
	)

	get_filename_component(_outputDir "${OUTPUT}" DIRECTORY)
	file(MAKE_DIRECTORY "${_outputDir}")
	file(WRITE "${OUTPUT}" "${_header}")

	set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${_configureDepends})
endfunction()
