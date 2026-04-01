set(KEYGEN_SOURCES
    ../crypto/bigint.cpp
    ../crypto/mini-gmp.c
    ../crypto/qrsaencryption.cpp
    main.cpp
    database.cpp
    mainwindow.cpp
    keygenshellcontroller.cpp
    keygenerationformcontroller.cpp
    organisationlistcontroller.cpp
    keylistcontroller.cpp
    keycsvexporter.cpp
    encrypt.cpp
    keygen.cpp
    keygenconfig.cpp
    keygensettingsdialog.cpp
    requester.cpp
    tokenadminclient.cpp
    tokenmanagementdialog.cpp
)

set(KEYGEN_HEADERS
    ../crypto/bigint.h
    ../crypto/mini-gmp.h
    ../crypto/minigmp_global.h
    ../crypto/qrsaencryption.h
    mainwindow.h
    keygenshellcontroller.h
    keygenerationformcontroller.h
    database.h
    organisationlistcontroller.h
    keylistcontroller.h
    keycsvexporter.h
    encrypt.h
    keygen.h
    keygenconfig.h
    keygensettingsdialog.h
    requester.h
    tokenadminclient.h
    tokenmanagementdialog.h
)

set(KEYGEN_FORMS
    mainwindow.ui
)

qt_add_executable(KeyGen WIN32
    ${KEYGEN_SOURCES}
    ${KEYGEN_HEADERS}
    ${KEYGEN_FORMS}
    ../resources/fonts.qrc
)

set_target_properties(KeyGen PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${APP_OUTPUT_DIR}"
    LIBRARY_OUTPUT_DIRECTORY "${APP_OUTPUT_DIR}"
    ARCHIVE_OUTPUT_DIRECTORY "${APP_OUTPUT_DIR}"
    AUTOMOC OFF
    AUTOMOC_COMPILER_PREDEFINES OFF
)

if(MINGW)
    target_compile_options(KeyGen PRIVATE -finput-charset=UTF-8 -fexec-charset=UTF-8)

    # MinGW driver launches cc1plus.exe from libexec, which does not sit next
    # to the runtime DLLs. Copy them into this target's build dir so object
    # compilation also works when make switches cwd into `keygen/`.
    get_filename_component(MINGW_BIN_DIR "${CMAKE_CXX_COMPILER}" DIRECTORY)
    foreach(MINGW_RUNTIME_DLL IN ITEMS libstdc++-6.dll libgcc_s_seh-1.dll libwinpthread-1.dll)
        if(EXISTS "${MINGW_BIN_DIR}/${MINGW_RUNTIME_DLL}")
            file(COPY "${MINGW_BIN_DIR}/${MINGW_RUNTIME_DLL}" DESTINATION "${CMAKE_CURRENT_BINARY_DIR}")
        endif()
    endforeach()
endif()

target_include_directories(KeyGen PRIVATE
    ${CMAKE_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/crypto
    ${CMAKE_SOURCE_DIR}/keygen
    ${APP_OUTPUT_DIR}/generated
)

target_link_libraries(KeyGen PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Network
)

add_dependencies(KeyGen increment_version generate_activation_key_headers)
enable_qt_deploy(KeyGen)

