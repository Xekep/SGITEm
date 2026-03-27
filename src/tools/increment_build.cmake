if(NOT DEFINED BUILD_NUMBER_FILE)
    message(FATAL_ERROR "BUILD_NUMBER_FILE is not set")
endif()

if(NOT DEFINED INCREMENT)
    set(INCREMENT 1)
endif()

if(NOT DEFINED VERSION_MAJOR)
    set(VERSION_MAJOR 3)
endif()
if(NOT DEFINED VERSION_MINOR)
    set(VERSION_MINOR 0)
endif()
if(NOT DEFINED VERSION_MICRO)
    set(VERSION_MICRO 0)
endif()

if(NOT DEFINED BUILD_NUMBER_OVERRIDE AND DEFINED ENV{BUILD_NUMBER_OVERRIDE})
    set(BUILD_NUMBER_OVERRIDE "$ENV{BUILD_NUMBER_OVERRIDE}")
endif()

if(DEFINED BUILD_NUMBER_OVERRIDE)
    string(STRIP "${BUILD_NUMBER_OVERRIDE}" BUILD_NUMBER_OVERRIDE)
    string(REGEX MATCH "^[0-9]+$" _valid_override "${BUILD_NUMBER_OVERRIDE}")
    if(_valid_override STREQUAL "")
        message(FATAL_ERROR "Invalid BUILD_NUMBER_OVERRIDE: '${BUILD_NUMBER_OVERRIDE}'")
    endif()
    set(VERSION_BUILD "${BUILD_NUMBER_OVERRIDE}")
else()
    get_filename_component(_state_dir "${BUILD_NUMBER_FILE}" DIRECTORY)
    file(MAKE_DIRECTORY "${_state_dir}")

    if(NOT EXISTS "${BUILD_NUMBER_FILE}")
        file(WRITE "${BUILD_NUMBER_FILE}" "0\n")
    endif()

    file(READ "${BUILD_NUMBER_FILE}" _build_raw)
    string(STRIP "${_build_raw}" _build_raw)
    if(_build_raw STREQUAL "")
        set(_build_raw "0")
    endif()
    string(REGEX MATCH "^[0-9]+$" _valid "${_build_raw}")
    if(_valid STREQUAL "")
        message(FATAL_ERROR "Invalid build number in ${BUILD_NUMBER_FILE}: '${_build_raw}'")
    endif()

    set(VERSION_BUILD "${_build_raw}")
    if(INCREMENT)
        math(EXPR VERSION_BUILD "${VERSION_BUILD} + 1")
    endif()

    file(WRITE "${BUILD_NUMBER_FILE}" "${VERSION_BUILD}\n")
endif()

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
