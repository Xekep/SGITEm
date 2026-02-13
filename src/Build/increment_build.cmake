if(NOT DEFINED VERSION_FILE)
    message(FATAL_ERROR "VERSION_FILE is not set")
endif()

if(NOT EXISTS "${VERSION_FILE}")
    message(FATAL_ERROR "VERSION_FILE does not exist: ${VERSION_FILE}")
endif()

if(NOT DEFINED INCREMENT)
    set(INCREMENT 1)
endif()

file(READ "${VERSION_FILE}" _ver)

foreach(_name MAJOR MINOR MICRO BUILD)
    string(REGEX MATCH "set\\(VERSION_${_name}[ \t]+([0-9]+)\\)" _m "${_ver}")
    if(NOT _m)
        message(FATAL_ERROR "Can't parse VERSION_${_name} from ${VERSION_FILE}")
    endif()
    set("VERSION_${_name}" "${CMAKE_MATCH_1}")
endforeach()

if(INCREMENT)
    math(EXPR VERSION_BUILD "${VERSION_BUILD} + 1")
endif()

set(_new_content
"set(VERSION_MAJOR ${VERSION_MAJOR})
set(VERSION_MINOR ${VERSION_MINOR})
set(VERSION_MICRO ${VERSION_MICRO})
set(VERSION_BUILD ${VERSION_BUILD})
")
file(WRITE "${VERSION_FILE}" "${_new_content}")

if(DEFINED OUTPUT_HEADER)
    get_filename_component(_out_dir "${OUTPUT_HEADER}" DIRECTORY)
    file(MAKE_DIRECTORY "${_out_dir}")
    file(WRITE "${OUTPUT_HEADER}"
"#pragma once
#define VERSION_MAJOR ${VERSION_MAJOR}
#define VERSION_MINOR ${VERSION_MINOR}
#define VERSION_MICRO ${VERSION_MICRO}
#define VERSION_BUILD ${VERSION_BUILD}
")
endif()
