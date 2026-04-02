set(KEYGEN_COMMON_SOURCES
    main.cpp
    database.cpp
    mainwindow.cpp
    keygenshellcontroller.cpp
    keygenerationformcontroller.cpp
    organisationlistcontroller.cpp
    keylistcontroller.cpp
    keycsvexporter.cpp
    keygenconfig.cpp
    keygensettingsdialog.cpp
    requester.cpp
    tokenadminclient.cpp
    tokenmanagementdialog.cpp
)

set(KEYGEN_LOCAL_SOURCES
    ../crypto/bigint.cpp
    ../crypto/mini-gmp.c
    ../crypto/qrsaencryption.cpp
    encrypt.cpp
    keygen.cpp
)

set(KEYGEN_COMMON_HEADERS
    mainwindow.h
    keygenshellcontroller.h
    keygenerationformcontroller.h
    database.h
    organisationlistcontroller.h
    keylistcontroller.h
    keycsvexporter.h
    keygenbuildprofile.h
    keygenconfig.h
    keygendtos.h
    keygensettingsdialog.h
    requester.h
    tokenadminclient.h
    tokenmanagementdialog.h
)

set(KEYGEN_LOCAL_HEADERS
    ../crypto/bigint.h
    ../crypto/mini-gmp.h
    ../crypto/minigmp_global.h
    ../crypto/qrsaencryption.h
    encrypt.h
    keygen.h
)

set(KEYGEN_FORMS
    mainwindow.ui
)

function(add_keygen_target target_name target_profile)
    set(target_sources ${KEYGEN_COMMON_SOURCES})
    set(target_headers ${KEYGEN_COMMON_HEADERS})

    if(target_profile STREQUAL "test")
        list(APPEND target_sources ${KEYGEN_LOCAL_SOURCES})
        list(APPEND target_headers ${KEYGEN_LOCAL_HEADERS})
    endif()

    qt_add_executable(${target_name} WIN32
        ${target_sources}
        ${target_headers}
        ${KEYGEN_FORMS}
        ../resources/fonts.qrc
    )

    set_target_properties(${target_name} PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${APP_OUTPUT_DIR}"
        LIBRARY_OUTPUT_DIRECTORY "${APP_OUTPUT_DIR}"
        ARCHIVE_OUTPUT_DIRECTORY "${APP_OUTPUT_DIR}"
        AUTOMOC OFF
        AUTOMOC_COMPILER_PREDEFINES OFF
    )

    if(MINGW)
        target_compile_options(${target_name} PRIVATE -finput-charset=UTF-8 -fexec-charset=UTF-8)

        get_filename_component(MINGW_BIN_DIR "${CMAKE_CXX_COMPILER}" DIRECTORY)
        foreach(MINGW_RUNTIME_DLL IN ITEMS libstdc++-6.dll libgcc_s_seh-1.dll libwinpthread-1.dll)
            if(EXISTS "${MINGW_BIN_DIR}/${MINGW_RUNTIME_DLL}")
                file(COPY "${MINGW_BIN_DIR}/${MINGW_RUNTIME_DLL}" DESTINATION "${CMAKE_CURRENT_BINARY_DIR}")
            endif()
        endforeach()
    endif()

    target_include_directories(${target_name} PRIVATE
        ${CMAKE_SOURCE_DIR}
        ${CMAKE_SOURCE_DIR}/crypto
        ${CMAKE_SOURCE_DIR}/keygen
        ${APP_OUTPUT_DIR}/generated
    )

    target_link_libraries(${target_name} PRIVATE
        Qt6::Core
        Qt6::Gui
        Qt6::Widgets
        Qt6::Network
    )

    if(target_profile STREQUAL "test")
        target_compile_definitions(${target_name} PRIVATE SGITEM_KEYGEN_TEST_BUILD=1)
        add_dependencies(${target_name} increment_version generate_activation_key_headers)
    else()
        target_compile_definitions(${target_name} PRIVATE SGITEM_KEYGEN_PROD_BUILD=1)
        add_dependencies(${target_name} increment_version)
    endif()

    enable_qt_deploy(${target_name})
endfunction()

add_keygen_target(KeyGen prod)
add_keygen_target(KeyGenTest test)
