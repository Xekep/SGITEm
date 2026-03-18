set(KEYGEN_SOURCES
    ../crypto/bigint.cpp
    ../crypto/mini-gmp.c
    ../crypto/qrsaencryption.cpp
    main.cpp
    database.cpp
    mainwindow.cpp
    encrypt.cpp
    keygen.cpp
    keygenconfig.cpp
    keygensettingsdialog.cpp
    requester.cpp
)

set(KEYGEN_HEADERS
    ../crypto/bigint.h
    ../crypto/mini-gmp.h
    ../crypto/minigmp_global.h
    ../crypto/qrsaencryption.h
    mainwindow.h
    database.h
    encrypt.h
    keygen.h
    keygenconfig.h
    keygensettingsdialog.h
    requester.h
)

set(KEYGEN_FORMS
    mainwindow.ui
)

set(KEYGEN_PLATFORM_SOURCES)
if(WIN32)
    list(APPEND KEYGEN_PLATFORM_SOURCES ../resources/KeyGen_resource.rc)
endif()

qt_add_executable(KeyGen WIN32
    ${KEYGEN_SOURCES}
    ${KEYGEN_HEADERS}
    ${KEYGEN_FORMS}
    ../resources/fonts.qrc
    ${KEYGEN_PLATFORM_SOURCES}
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

add_dependencies(KeyGen increment_version)
enable_qt_deploy(KeyGen)

